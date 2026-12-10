// スナップショットテストを1件実行する。
//
//   kirsch_snapshot_runner <kirsch のパス> <case.kirsch>
//   kirsch_snapshot_runner <kirsch のパス> <プロジェクトのディレクトリ>
//
// <case.kirsch> の期待値を読み取り、`<kirsch> run <case.kirsch>` を実行して結果と比べる。
// ディレクトリ（kirsch.toml のあるプロジェクト）なら、一時ディレクトリに写してから、そこで
// `<kirsch> run` を実行する（target/ をソースの木に作らないように）。期待値は src/main.kirsch と、
// src の下のほかの .kirsch（名前の順）から読む。
// 終了コード: 0 = 合格, 1 = 不合格, 2 = 実行できなかった（引数の誤りなど）

#include "snapshot/expectation.hpp"

#include <reproc++/drain.hpp>
#include <reproc++/reproc.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <expected>
#include <filesystem>
#include <format>
#include <fstream>
#include <print>
#include <span>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

namespace {

constexpr int kPass = 0;
constexpr int kFail = 1;
constexpr int kError = 2;

std::expected<std::string, std::string> read_file(const std::string& path) {
    const std::ifstream file{path, std::ios::binary};
    if (!file) {
        return std::unexpected{std::format("ファイルを開けない: {}", path)};
    }
    std::ostringstream contents;
    contents << file.rdbuf();
    return std::move(contents).str();
}

// プロジェクトの .kirsch の中身をつなげたもの（src/main.kirsch が先頭、残りはパスの順）。
std::expected<std::string, std::string> read_project(const std::filesystem::path& root) {
    std::vector<std::filesystem::path> files;
    std::error_code ec;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(root / "src", ec)) {
        if (entry.is_regular_file() && entry.path().extension() == ".kirsch" &&
            entry.path() != root / "src" / "main.kirsch") {
            files.push_back(entry.path());
        }
    }
    if (ec) {
        return std::unexpected{
            std::format("{} を読めない: {}", (root / "src").string(), ec.message())};
    }
    std::ranges::sort(files);
    files.insert(files.begin(), root / "src" / "main.kirsch");
    std::string text;
    for (const auto& file : files) {
        const auto contents = read_file(file.string());
        if (!contents) {
            return std::unexpected{contents.error()};
        }
        text += *contents;
        if (!text.empty() && text.back() != '\n') {
            text += '\n';
        }
    }
    return text;
}

std::expected<kirsch::snapshot::RunResult, std::string> run(const std::vector<std::string>& args,
                                                            const std::string& working_dir = {}) {
    reproc::process process;
    reproc::options options;
    if (!working_dir.empty()) {
        options.working_directory = working_dir.c_str();
    }
    options.redirect.in.type = reproc::redirect::discard;
    options.redirect.out.type = reproc::redirect::pipe;
    options.redirect.err.type = reproc::redirect::pipe;

    if (const std::error_code ec = process.start(args, options)) {
        return std::unexpected{std::format("{} を起動できない: {}", args.front(), ec.message())};
    }

    kirsch::snapshot::RunResult result;
    if (const std::error_code ec = reproc::drain(process, reproc::sink::string{result.out},
                                                 reproc::sink::string{result.err})) {
        return std::unexpected{std::format("出力を読めない: {}", ec.message())};
    }

    const auto [status, ec] = process.wait(reproc::infinite);
    if (ec) {
        return std::unexpected{std::format("終了を待てない: {}", ec.message())};
    }
    result.exit_code = status;
    return result;
}

} // namespace

// main の引数の型は規格で決まっているので const を付けられない。
// std::format の例外は書式文字列の誤りでしか起きず、書式文字列はコンパイル時に検査される。
int main(int argc, char** argv) { // NOLINT(misc-const-correctness,bugprone-exception-escape)
    const std::span<char*> raw_args{argv, static_cast<std::size_t>(argc)};
    const std::vector<std::string> args(raw_args.begin(), raw_args.end());
    if (args.size() != 3) {
        std::println(stderr,
                     "[ERROR] 使い方: kirsch_snapshot_runner <kirsch のパス> <case.kirsch>");
        return kError;
    }
    const std::string& kirsch = args.at(1);
    const std::string& case_path = args.at(2);

    std::error_code ec;
    const bool is_project = std::filesystem::is_directory(case_path, ec);
    const auto source = is_project ? read_project(case_path) : read_file(case_path);
    if (!source) {
        std::println(stderr, "[ERROR] {}", source.error());
        return kError;
    }

    const auto expectations = kirsch::snapshot::parse_expectations(*source);
    if (!expectations) {
        std::println("[FAIL] {}: 期待値の書き方が誤っている: {}", case_path, expectations.error());
        return kFail;
    }

    std::filesystem::path work;
    if (is_project) {
        work =
            std::filesystem::temp_directory_path() /
            std::format("kirsch-project-{}", std::filesystem::path{case_path}.filename().string());
        std::filesystem::remove_all(work, ec);
        std::filesystem::copy(case_path, work, std::filesystem::copy_options::recursive, ec);
        if (ec) {
            std::println(stderr, "[ERROR] {}: 一時ディレクトリに写せない: {}", case_path,
                         ec.message());
            return kError;
        }
    }
    const auto result =
        is_project ? run({kirsch, "run"}, work.string()) : run({kirsch, "run", case_path});
    if (is_project) {
        std::filesystem::remove_all(work, ec);
    }
    if (!result) {
        std::println(stderr, "[ERROR] {}: {}", case_path, result.error());
        return kError;
    }

    if (const auto checked = kirsch::snapshot::check(*expectations, *result); !checked) {
        std::print("[FAIL] {}: {}", case_path, checked.error());
        return kFail;
    }

    // デバッグビルドの循環参照のリークの報告（kirsch/rc.hpp）が出たら不合格にする。サンプルは
    // リークしないこと
    if (result->err.contains("解放されていないオブジェクト")) {
        std::print("[FAIL] {}: 循環参照のリークが報告された:\n{}", case_path, result->err);
        return kFail;
    }

    std::println("[PASS] {}", case_path);
    return kPass;
}
