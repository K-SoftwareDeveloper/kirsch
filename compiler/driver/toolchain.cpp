#include "driver/toolchain.hpp"

#include "i18n/i18n.hpp"

#include <reproc++/drain.hpp>
#include <reproc++/reproc.hpp>
#include <unistd.h>

#include <array>
#include <cstdlib>
#include <expected>
#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#ifndef KIRSCH_SOURCE_RUNTIME_INCLUDE
#error "KIRSCH_SOURCE_RUNTIME_INCLUDE must be defined"
#endif

namespace kirsch::driver {

namespace {

// 環境変数の値。設定されていないか空なら nullopt。
std::optional<std::string> env(const char* name) {
    const char* value = std::getenv(name); // NOLINT(concurrency-mt-unsafe)
    if (value == nullptr || *value == '\0') {
        return std::nullopt;
    }
    return std::string{value};
}

bool is_executable(const std::filesystem::path& path) {
    std::error_code ec;
    return std::filesystem::is_regular_file(path, ec) && ::access(path.c_str(), X_OK) == 0;
}

// name のプログラムを PATH から探す。name に / が含まれていれば、そのパスを調べる。
std::optional<std::filesystem::path> find_program(const std::string& name) {
    if (name.contains('/')) {
        if (is_executable(name)) {
            return std::filesystem::path{name};
        }
        return std::nullopt;
    }
    const std::optional<std::string> path_env = env("PATH");
    if (!path_env) {
        return std::nullopt;
    }
    std::string_view rest = *path_env;
    while (true) {
        const std::size_t colon = rest.find(':');
        const std::string_view dir = rest.substr(0, colon);
        // 空の要素はカレントディレクトリを表す
        std::filesystem::path candidate =
            std::filesystem::path{dir.empty() ? "." : std::string{dir}} / name;
        if (is_executable(candidate)) {
            return candidate;
        }
        if (colon == std::string_view::npos) {
            return std::nullopt;
        }
        rest.remove_prefix(colon + 1);
    }
}

std::expected<std::vector<std::string>, diag::Diagnostic> find_cxx() {
    if (const std::optional<std::string> cxx = env("CXX")) {
        std::vector<std::string> command = split_words(*cxx);
        if (!command.empty()) {
            if (find_program(command.front())) {
                return command;
            }
            return std::unexpected{
                diag::Diagnostic::error(diag::Code::CxxCompilerNotFound,
                                        i18n::tr("C++ コンパイラが見つからない"))
                    .note(i18n::format("環境変数 CXX に指定された `{}` が見つからない",
                                       command.front()))};
        }
    }
    for (const char* name : {"clang++", "g++", "c++"}) {
        if (find_program(name)) {
            return std::vector<std::string>{name};
        }
    }
    return std::unexpected{
        diag::Diagnostic::error(diag::Code::CxxCompilerNotFound,
                                i18n::tr("C++ コンパイラが見つからない"))
            .note(i18n::tr("PATH に clang++ も g++ も c++ もない"))
            .help(i18n::tr(
                "Clang 19 以上か GCC 14 以上をインストールするか、環境変数 CXX で指定する"))};
}

bool has_runtime(const std::filesystem::path& dir) {
    std::error_code ec;
    return std::filesystem::is_regular_file(dir / "kirsch" / "runtime.hpp", ec);
}

std::optional<std::filesystem::path> executable_dir() {
    std::error_code ec;
    const std::filesystem::path self = std::filesystem::read_symlink("/proc/self/exe", ec);
    if (ec) {
        return std::nullopt;
    }
    return self.parent_path();
}

std::expected<std::filesystem::path, diag::Diagnostic> find_runtime_include() {
    if (const std::optional<std::string> dir = env("KIRSCH_RUNTIME_INCLUDE")) {
        if (has_runtime(*dir)) {
            return std::filesystem::path{*dir};
        }
        return std::unexpected{
            diag::Diagnostic::error(diag::Code::RuntimeNotFound,
                                    i18n::tr("kirsch のランタイムライブラリが見つからない"))
                .note(i18n::format("環境変数 KIRSCH_RUNTIME_INCLUDE に指定された {} に "
                                   "kirsch/runtime.hpp がない",
                                   *dir))};
    }
    if (const std::optional<std::filesystem::path> exe = executable_dir()) {
        const std::filesystem::path installed =
            *exe / ".." / "share" / "kirsch" / "runtime" / "include";
        if (has_runtime(installed)) {
            return installed.lexically_normal();
        }
    }
    std::filesystem::path source_tree{KIRSCH_SOURCE_RUNTIME_INCLUDE};
    if (has_runtime(source_tree)) {
        return source_tree;
    }
    return std::unexpected{
        diag::Diagnostic::error(diag::Code::RuntimeNotFound,
                                i18n::tr("kirsch のランタイムライブラリが見つからない"))
            .help(i18n::tr("環境変数 KIRSCH_RUNTIME_INCLUDE に runtime/include のパスを指定する"))};
}

} // namespace

std::optional<std::filesystem::path> find_in_path(const std::string& name) {
    return find_program(name);
}

std::optional<std::string> env_value(const char* name) {
    return env(name);
}

std::expected<CommandResult, std::string>
run_command(const std::vector<std::string>& args,
            const std::vector<std::pair<std::string, std::string>>& extra_env) {
    reproc::process process;
    reproc::options options;
    options.redirect.in.type = reproc::redirect::discard;
    options.redirect.out.type = reproc::redirect::pipe;
    options.redirect.err.type = reproc::redirect::pipe;
    options.env.behavior = reproc::env::extend;
    options.env.extra = reproc::env{extra_env};
    if (const std::error_code ec = process.start(args, options)) {
        return std::unexpected{i18n::format("{} を起動できない: {}", args.front(), ec.message())};
    }
    CommandResult result;
    if (const std::error_code ec = reproc::drain(process, reproc::sink::string{result.output},
                                                 reproc::sink::string{result.output})) {
        return std::unexpected{i18n::format("{} の出力を読めない: {}", args.front(), ec.message())};
    }
    const auto [status, ec] = process.wait(reproc::infinite);
    if (ec) {
        return std::unexpected{i18n::format("{} の終了を待てない: {}", args.front(), ec.message())};
    }
    result.status = status;
    return result;
}

std::vector<std::string> split_words(std::string_view text) {
    constexpr std::string_view kSpaces = " \t\n";
    std::vector<std::string> words;
    while (true) {
        const std::size_t begin = text.find_first_not_of(kSpaces);
        if (begin == std::string_view::npos) {
            return words;
        }
        text.remove_prefix(begin);
        const std::size_t end = text.find_first_of(kSpaces);
        words.emplace_back(text.substr(0, end));
        if (end == std::string_view::npos) {
            return words;
        }
        text.remove_prefix(end);
    }
}

std::expected<Toolchain, diag::Diagnostic> find_toolchain() {
    auto cxx = find_cxx();
    if (!cxx) {
        return std::unexpected{std::move(cxx.error())};
    }
    auto runtime = find_runtime_include();
    if (!runtime) {
        return std::unexpected{std::move(runtime.error())};
    }
    return Toolchain{.cxx = std::move(*cxx), .runtime_include = std::move(*runtime)};
}

std::expected<void, diag::Diagnostic> compile_cpp(const Toolchain& toolchain,
                                                  const std::filesystem::path& source,
                                                  const std::filesystem::path& output,
                                                  const CompileOptions& options) {
    // 共通のオプション（-fno-exceptions / -fexceptions は呼ぶ側で足す）
    const auto common = [&](std::string_view exceptions) {
        std::vector<std::string> args = toolchain.cxx;
        args.emplace_back("-std=c++23");
        args.emplace_back(exceptions);
        if (options.release) {
            args.emplace_back("-O2");
            args.emplace_back("-DNDEBUG");
        } else {
            args.emplace_back("-g");
            args.emplace_back("-O0");
        }
        args.emplace_back("-I" + toolchain.runtime_include.string());
        // ランタイムのメッセージ（panic など）の言語（runtime/include/kirsch/lang.hpp）
        if (i18n::language() == i18n::Language::Japanese) {
            args.emplace_back("-DKIRSCH_LANG_JA");
        }
        for (const std::filesystem::path& dir : options.include_dirs) {
            args.emplace_back("-I" + dir.string());
        }
        if (const std::optional<std::string> extra = env("KIRSCH_CXXFLAGS")) {
            for (std::string& flag : split_words(*extra)) {
                args.push_back(std::move(flag));
            }
        }
        return args;
    };

    const auto failed = [&](std::string detail) {
        return std::unexpected{
            diag::Diagnostic::error(
                diag::Code::CxxCompileFailed,
                i18n::tr("生成した C++ のコンパイルに失敗した（kirsch の内部エラー）"))
                .note(std::move(detail))
                .help(
                    i18n::tr("kirsch のバグなので、元の .kirsch ファイルを添えて報告してほしい"))};
    };

    const auto run =
        [&](const std::vector<std::string>& args) -> std::expected<void, diag::Diagnostic> {
        reproc::process process;
        reproc::options process_options;
        process_options.redirect.in.type = reproc::redirect::discard;
        process_options.redirect.out.type = reproc::redirect::pipe;
        process_options.redirect.err.type = reproc::redirect::pipe;
        if (const std::error_code ec = process.start(args, process_options)) {
            return failed(i18n::format("{} を起動できない: {}", args.front(), ec.message()));
        }
        std::string out;
        if (const std::error_code ec =
                reproc::drain(process, reproc::sink::string{out}, reproc::sink::string{out})) {
            return failed(i18n::format("C++ コンパイラの出力を読めない: {}", ec.message()));
        }
        const auto [status, ec] = process.wait(reproc::infinite);
        if (ec) {
            return failed(i18n::format("C++ コンパイラの終了を待てない: {}", ec.message()));
        }
        if (status != 0) {
            std::string command;
            for (const std::string& arg : args) {
                if (!command.empty()) {
                    command += ' ';
                }
                command += arg;
            }
            return failed(i18n::format("実行したコマンド: {}\n{}", command, out));
        }
        return {};
    };

    std::vector<std::string> args = common(options.exceptions ? "-fexceptions" : "-fno-exceptions");
    args.push_back(source.string());
    if (!options.bridge.empty()) {
        // C++ の関数を呼ぶラッパーだけは例外を有効にしてコンパイルする
        std::filesystem::path object = options.bridge;
        object.replace_extension(".o");
        std::vector<std::string> bridge_args = common("-fexceptions");
        bridge_args.emplace_back("-c");
        bridge_args.push_back(options.bridge.string());
        bridge_args.emplace_back("-o");
        bridge_args.push_back(object.string());
        if (auto compiled = run(bridge_args); !compiled) {
            return compiled;
        }
        args.push_back(object.string());
    }
    args.emplace_back("-o");
    args.push_back(output.string());
    return run(args);
}

} // namespace kirsch::driver
