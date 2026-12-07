// スナップショットテストを1件実行する。
//
//   kirsch_snapshot_runner <kirsch のパス> <case.ks>
//
// <case.ks> の期待値を読み取り、`<kirsch> run <case.ks>` を実行して結果と比べる。
// 終了コード: 0 = 合格, 1 = 不合格, 2 = 実行できなかった（引数の誤りなど）

#include "snapshot/expectation.hpp"

#include <reproc++/drain.hpp>
#include <reproc++/reproc.hpp>

#include <cstddef>
#include <cstdio>
#include <expected>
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

std::expected<kirsch::snapshot::RunResult, std::string> run(const std::vector<std::string>& args) {
    reproc::process process;
    reproc::options options;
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
        std::println(stderr, "[ERROR] 使い方: kirsch_snapshot_runner <kirsch のパス> <case.ks>");
        return kError;
    }
    const std::string& kirsch = args.at(1);
    const std::string& case_path = args.at(2);

    const auto source = read_file(case_path);
    if (!source) {
        std::println(stderr, "[ERROR] {}", source.error());
        return kError;
    }

    const auto expectations = kirsch::snapshot::parse_expectations(*source);
    if (!expectations) {
        std::println("[FAIL] {}: 期待値の書き方が誤っている: {}", case_path, expectations.error());
        return kFail;
    }

    const auto result = run({kirsch, "run", case_path});
    if (!result) {
        std::println(stderr, "[ERROR] {}: {}", case_path, result.error());
        return kError;
    }

    if (const auto checked = kirsch::snapshot::check(*expectations, *result); !checked) {
        std::print("[FAIL] {}: {}", case_path, checked.error());
        return kFail;
    }

    std::println("[PASS] {}", case_path);
    return kPass;
}
