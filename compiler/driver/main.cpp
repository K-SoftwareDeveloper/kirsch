// kirsch コマンド（docs/spec.md §11）。
//
//   kirsch build <file.ks> [-o <出力>] [--release] [--emit-cpp <path>]
//   kirsch run   <file.ks> [--release] [-- <プログラムの引数>...]
//
// M1 では単一の .ks ファイルだけを扱う（kirsch.toml を使うプロジェクトのビルドは M7）。
//
// 終了コード:
//   build  成功なら 0、コンパイルエラーなどで失敗したら 1
//   run    ビルドに失敗したら 1。成功したら、実行したプログラムの終了コード
//          （シグナルで止まったときは 128 + シグナル番号）

#include "diag/diagnostic.hpp"
#include "diag/render.hpp"
#include "driver/compile.hpp"
#include "driver/toolchain.hpp"
#include "source/source_manager.hpp"

#include <kirsch/version.hpp>

#include <CLI/CLI.hpp>
#include <reproc++/reproc.hpp>

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <expected>
#include <filesystem>
#include <format>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace {

using kirsch::diag::Diagnostic;
using kirsch::diag::DiagnosticEngine;
using kirsch::source::SourceManager;

constexpr int kFailure = 1;

// reproc は、シグナルで止まったプロセスの終了状態を 255 + シグナル番号で返す
constexpr int kReprocSignalOffset = 255;

void print_diagnostic(const Diagnostic& diagnostic, const SourceManager& sources) {
    const kirsch::diag::RenderOptions options{
        .color = kirsch::diag::should_use_color(stderr),
    };
    const std::string text = kirsch::diag::render(diagnostic, sources, options);
    std::fwrite(text.data(), 1, text.size(), stderr);
}

void print_diagnostics(const DiagnosticEngine& diagnostics, const SourceManager& sources) {
    for (const Diagnostic& d : diagnostics.diagnostics()) {
        print_diagnostic(d, sources);
    }
}

// 一時ディレクトリ。破棄するときに中身ごと消す。
class TempDir {
public:
    static std::expected<TempDir, std::string> create() {
        std::error_code ec;
        const std::filesystem::path base = std::filesystem::temp_directory_path(ec);
        if (ec) {
            return std::unexpected{ec.message()};
        }
        std::string pattern = (base / "kirsch-XXXXXX").string();
        if (::mkdtemp(pattern.data()) == nullptr) {
            return std::unexpected{std::error_code{errno, std::generic_category()}.message()};
        }
        return TempDir{std::filesystem::path{pattern}};
    }

    TempDir(TempDir&& other) noexcept : path_(std::exchange(other.path_, {})) {}

    TempDir& operator=(TempDir&&) = delete;
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;

    ~TempDir() {
        if (!path_.empty()) {
            std::error_code ec;
            std::filesystem::remove_all(path_, ec);
        }
    }

    [[nodiscard]] const std::filesystem::path& path() const { return path_; }

private:
    explicit TempDir(std::filesystem::path path) : path_(std::move(path)) {}

    std::filesystem::path path_;
};

Diagnostic cannot_write(const std::filesystem::path& path, std::string_view reason) {
    return Diagnostic::error(kirsch::diag::Code::CannotWriteFile,
                             std::format("{} を書き込めない", path.string()))
        .note(std::string{reason});
}

std::expected<void, Diagnostic> write_file(const std::filesystem::path& path,
                                           std::string_view contents) {
    std::ofstream out{path, std::ios::binary | std::ios::trunc};
    if (!out) {
        return std::unexpected{cannot_write(path, "ファイルを開けない")};
    }
    out.write(contents.data(), static_cast<std::streamsize>(contents.size()));
    out.close();
    if (!out) {
        return std::unexpected{cannot_write(path, "書き込みに失敗した")};
    }
    return {};
}

struct BuildRequest {
    std::string source;
    std::filesystem::path output;
    bool release = false;
    // 空でなければ、生成した C++ をここにも書き出す。
    std::string emit_cpp;
};

// .ks ファイルから実行ファイルを作る。診断はすべて表示する。成功したら true。
bool build(const BuildRequest& request, const std::filesystem::path& work_dir) {
    SourceManager sources;
    DiagnosticEngine diagnostics;
    const std::optional<std::string> cpp =
        kirsch::driver::compile_to_cpp(request.source, sources, diagnostics);
    print_diagnostics(diagnostics, sources);
    if (!cpp) {
        return false;
    }

    const auto fail = [&](const Diagnostic& d) {
        print_diagnostic(d, sources);
        return false;
    };

    if (!request.emit_cpp.empty()) {
        if (auto written = write_file(request.emit_cpp, *cpp); !written) {
            return fail(written.error());
        }
    }

    const auto toolchain = kirsch::driver::find_toolchain();
    if (!toolchain) {
        return fail(toolchain.error());
    }
    const std::filesystem::path cpp_path = work_dir / "main.cpp";
    if (auto written = write_file(cpp_path, *cpp); !written) {
        return fail(written.error());
    }
    const auto compiled = kirsch::driver::compile_cpp(*toolchain, cpp_path, request.output,
                                                      {.release = request.release});
    if (!compiled) {
        return fail(compiled.error());
    }
    return true;
}

// `kirsch build` の出力先を決めていないときの既定値: ソースの拡張子を取ったもの
// （拡張子がなければ .out を付ける。ソースを上書きしないため）。
std::filesystem::path default_output(const std::string& source) {
    std::filesystem::path path{source};
    if (path.has_extension()) {
        return path.replace_extension();
    }
    return path += ".out";
}

std::expected<TempDir, int> make_work_dir() {
    auto dir = TempDir::create();
    if (!dir) {
        const SourceManager none;
        print_diagnostic(
            Diagnostic::error(kirsch::diag::Code::CannotWriteFile, "一時ディレクトリを作れない")
                .note(dir.error()),
            none);
        return std::unexpected{kFailure};
    }
    return std::move(*dir);
}

int run_build(BuildRequest request) {
    if (request.output.empty()) {
        request.output = default_output(request.source);
    }
    auto work_dir = make_work_dir();
    if (!work_dir) {
        return work_dir.error();
    }
    return build(request, work_dir->path()) ? 0 : kFailure;
}

int run_program(const std::filesystem::path& binary, const std::vector<std::string>& args) {
    std::vector<std::string> command{binary.string()};
    command.insert(command.end(), args.begin(), args.end());

    // kirsch 自身の出力を先に書き出しておく（プログラムの出力と順番が入れ替わらないように）
    std::fflush(stdout);
    std::fflush(stderr);

    reproc::process process;
    reproc::options options;
    options.redirect.parent = true;
    const SourceManager none;
    if (const std::error_code ec = process.start(command, options)) {
        print_diagnostic(Diagnostic::error(kirsch::diag::Code::CannotRunProgram,
                                           "ビルドしたプログラムを起動できない")
                             .note(ec.message()),
                         none);
        return kFailure;
    }
    const auto [status, ec] = process.wait(reproc::infinite);
    if (ec) {
        print_diagnostic(
            Diagnostic::error(kirsch::diag::Code::CannotRunProgram, "プログラムの終了を待てない")
                .note(ec.message()),
            none);
        return kFailure;
    }
    if (status > kReprocSignalOffset) {
        const int signal = status - kReprocSignalOffset;
        const std::string message = std::format("プログラムがシグナル {} で止まった\n", signal);
        std::fputs(message.c_str(), stderr);
        return 128 + signal;
    }
    return status;
}

int run_run(const std::string& source, bool release, const std::vector<std::string>& args) {
    auto work_dir = make_work_dir();
    if (!work_dir) {
        return work_dir.error();
    }
    const std::filesystem::path binary = work_dir->path() / "program";
    const BuildRequest request{
        .source = source,
        .output = binary,
        .release = release,
        .emit_cpp = {},
    };
    if (!build(request, work_dir->path())) {
        return kFailure;
    }
    return run_program(binary, args);
}

} // namespace

// main の引数の型は規格で決まっているので const を付けられない。
// 標準ライブラリ（std::format など）はメモリ不足などで例外を投げうるが、kirsch のコードは
// 例外を受け止めない方針なので、そのときはプログラムが終了してよい。
// NOLINTNEXTLINE(misc-const-correctness,bugprone-exception-escape)
int main(int argc, char** argv) {
    CLI::App app{"kirsch: a programming language that compiles to C++23", "kirsch"};
    app.set_version_flag("-V,--version", std::string{"kirsch "} + std::string{kirsch::version});
    app.require_subcommand(1);

    BuildRequest build_request;
    CLI::App* build_cmd = app.add_subcommand("build", "Build an executable from a .ks file");
    build_cmd->add_option("file", build_request.source, "The .ks file to build")->required();
    std::string output;
    build_cmd->add_option("-o,--output", output,
                          "Output executable (default: the file name without .ks)");
    build_cmd->add_flag("--release", build_request.release,
                        "Optimize, and wrap around on integer overflow instead of panicking");
    build_cmd->add_option("--emit-cpp", build_request.emit_cpp,
                          "Also write the generated C++ to this path");

    std::string run_source;
    bool run_release = false;
    std::vector<std::string> run_args;
    CLI::App* run_cmd = app.add_subcommand("run", "Build a .ks file and run it");
    run_cmd->add_option("file", run_source, "The .ks file to run")->required();
    run_cmd->add_flag("--release", run_release,
                      "Optimize, and wrap around on integer overflow instead of panicking");
    run_cmd->add_option("args", run_args, "Arguments for the program (after --)");

    // CLI11 は解析エラーを例外で知らせる。kirsch のコードは例外を使わない方針
    // (docs/tech-stack.md §2.1) なので、CLI11 との境界であるここでだけ受け止める。
    CLI11_PARSE(app, argc, argv);

    if (build_cmd->parsed()) {
        build_request.output = output;
        return run_build(std::move(build_request));
    }
    if (run_cmd->parsed()) {
        return run_run(run_source, run_release, run_args);
    }
    return kFailure;
}
