#include "driver/cmake_build.hpp"

#include <reproc++/drain.hpp>
#include <reproc++/reproc.hpp>

#include <expected>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace kirsch::driver {

namespace {

// CMake の引用符付きの引数にする（"..." の中の \ " $ をエスケープする）。
std::string cmake_quote(std::string_view text) {
    std::string out = "\"";
    for (const char c : text) {
        if (c == '\\' || c == '"' || c == '$') {
            out += '\\';
        }
        out += c;
    }
    out += '"';
    return out;
}

std::string join(const std::vector<std::string>& words, std::string_view separator) {
    std::string out;
    for (const std::string& word : words) {
        if (!out.empty()) {
            out += separator;
        }
        out += word;
    }
    return out;
}

diag::Diagnostic build_failed(std::string message, std::string detail) {
    return diag::Diagnostic::error(diag::Code::BuildFailed, std::move(message))
        .note(std::move(detail));
}

diag::Diagnostic cannot_write(const std::filesystem::path& path, std::string_view reason) {
    return diag::Diagnostic::error(diag::Code::CannotWriteFile,
                                   std::format("{} を書き込めない", path.string()))
        .note(std::string{reason});
}

std::optional<std::string> read_file(const std::filesystem::path& path) {
    const std::ifstream in{path, std::ios::binary};
    if (!in) {
        return std::nullopt;
    }
    std::ostringstream text;
    text << in.rdbuf();
    return std::move(text).str();
}

// contents を path に書く。中身が同じなら書かない（ファイルの更新時刻を変えると、Ninja が
// コンパイルし直すため）。
std::expected<void, diag::Diagnostic> write_if_changed(const std::filesystem::path& path,
                                                       std::string_view contents) {
    if (const std::optional<std::string> old = read_file(path); old && *old == contents) {
        return {};
    }
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    if (ec) {
        return std::unexpected{cannot_write(path.parent_path(), ec.message())};
    }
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

// gen/ にある、files に含まれないファイル（消したモジュールのもの）を消す。
void remove_stale(const std::filesystem::path& gen, const std::vector<codegen::CppFile>& files) {
    std::set<std::filesystem::path> keep;
    for (const codegen::CppFile& file : files) {
        keep.insert((gen / file.path).lexically_normal());
    }
    std::error_code ec;
    std::vector<std::filesystem::path> stale;
    for (auto it = std::filesystem::recursive_directory_iterator{gen, ec};
         !ec && it != std::filesystem::recursive_directory_iterator{}; it.increment(ec)) {
        if (it->is_regular_file(ec) && !keep.contains(it->path().lexically_normal())) {
            stale.push_back(it->path());
        }
    }
    for (const std::filesystem::path& path : stale) {
        std::filesystem::remove(path, ec);
    }
}

struct CommandResult {
    int status = -1;
    std::string output;
};

// コマンドを実行して、終了コードと出力（標準出力と標準エラー出力を合わせたもの）を返す。
std::expected<CommandResult, std::string> run_command(const std::vector<std::string>& args) {
    reproc::process process;
    reproc::options options;
    options.redirect.in.type = reproc::redirect::discard;
    options.redirect.out.type = reproc::redirect::pipe;
    options.redirect.err.type = reproc::redirect::pipe;
    if (const std::error_code ec = process.start(args, options)) {
        return std::unexpected{std::format("{} を起動できない: {}", args.front(), ec.message())};
    }
    CommandResult result;
    if (const std::error_code ec = reproc::drain(process, reproc::sink::string{result.output},
                                                 reproc::sink::string{result.output})) {
        return std::unexpected{std::format("{} の出力を読めない: {}", args.front(), ec.message())};
    }
    const auto [status, ec] = process.wait(reproc::infinite);
    if (ec) {
        return std::unexpected{std::format("{} の終了を待てない: {}", args.front(), ec.message())};
    }
    result.status = status;
    return result;
}

// コマンドを実行する。失敗したら E0016（message と、コマンドとその出力）。
std::expected<void, diag::Diagnostic> run_step(const std::vector<std::string>& args,
                                               std::string message) {
    auto result = run_command(args);
    if (!result) {
        return std::unexpected{build_failed(std::move(message), std::move(result.error()))};
    }
    if (result->status != 0) {
        return std::unexpected{
            build_failed(std::move(message),
                         std::format("実行したコマンド: {}\n{}", join(args, " "), result->output))};
    }
    return {};
}

std::expected<std::filesystem::path, diag::Diagnostic> find_tool(const std::string& name,
                                                                 std::string_view help) {
    if (std::optional<std::filesystem::path> path = find_in_path(name)) {
        return std::filesystem::absolute(*path);
    }
    return std::unexpected{diag::Diagnostic::error(
                               diag::Code::BuildToolNotFound,
                               std::format("{} が見つからない（プロジェクトのビルドに使う）", name))
                               .help(std::string{help})};
}

// C++ コンパイラのコマンドを、ランチャー（ccache など）・コンパイラ・追加のオプションに分ける。
struct CompilerCommand {
    std::string launcher;
    std::string compiler;
    std::vector<std::string> flags;
};

CompilerCommand split_compiler(const std::vector<std::string>& cxx) {
    CompilerCommand result;
    std::size_t i = 0;
    if (cxx.size() > 1) {
        const std::string first = std::filesystem::path{cxx.front()}.filename().string();
        if (first == "ccache" || first == "sccache") {
            result.launcher = cxx.front();
            i = 1;
        }
    }
    result.compiler = cxx.at(i);
    // CMake にはフルパスで渡す（PATH の探し方の違いでコンパイラが変わらないように）
    if (const std::optional<std::filesystem::path> path = find_in_path(result.compiler)) {
        result.compiler = std::filesystem::absolute(*path).string();
    }
    for (++i; i < cxx.size(); ++i) {
        result.flags.push_back(cxx.at(i));
    }
    return result;
}

} // namespace

std::string generate_cmake_lists(const CMakeProject& project) {
    std::string sources;
    for (const std::string& source : project.sources) {
        sources += std::format("\n    {}", cmake_quote("gen/" + source));
    }
    return std::format(
        R"(# このファイルは kirsch が生成した。編集しないこと。
cmake_minimum_required(VERSION 3.25)
project(kirsch_{0} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_FLAGS_DEBUG "-g -O0")
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -DNDEBUG")

add_executable(kirsch_program{1}
)
target_include_directories(kirsch_program PRIVATE
    "${{CMAKE_CURRENT_SOURCE_DIR}}/gen"
    {2}
)
target_compile_options(kirsch_program PRIVATE -fno-exceptions ${{KIRSCH_CXXFLAGS}})
set_target_properties(kirsch_program PROPERTIES
    OUTPUT_NAME {3}
    RUNTIME_OUTPUT_DIRECTORY "${{KIRSCH_OUTPUT_DIR}}"
)
)",
        project.name, sources, cmake_quote(project.runtime_include.string()),
        cmake_quote(project.name));
}

std::filesystem::path project_output(const ProjectBuild& build) {
    return build.root / "target" / (build.release ? "release" : "debug") / build.name;
}

std::expected<void, diag::Diagnostic> build_project(const ProjectBuild& build,
                                                    const std::vector<codegen::CppFile>& files,
                                                    const Toolchain& toolchain) {
    const auto cmake = find_tool("cmake", "CMake 3.25 以上をインストールする");
    if (!cmake) {
        return std::unexpected{cmake.error()};
    }
    const auto ninja = find_tool("ninja", "Ninja をインストールする");
    if (!ninja) {
        return std::unexpected{ninja.error()};
    }

    const std::filesystem::path target = build.root / "target";
    const std::filesystem::path gen = target / "gen";
    CMakeProject project{.name = build.name, .sources = {}, .runtime_include = {}};
    project.runtime_include = toolchain.runtime_include;
    for (const codegen::CppFile& file : files) {
        if (auto written = write_if_changed(gen / file.path, file.content); !written) {
            return written;
        }
        if (file.path.ends_with(".cpp")) {
            project.sources.push_back(file.path);
        }
    }
    remove_stale(gen, files);
    if (auto written = write_if_changed(target / "CMakeLists.txt", generate_cmake_lists(project));
        !written) {
        return written;
    }

    // 構成（configure）の引数。前回と同じなら構成し直さない（CMakeLists.txt が変われば、
    // ビルドのときに CMake が自分で構成し直す）
    const std::filesystem::path out_dir = project_output(build).parent_path();
    const std::filesystem::path cmake_dir = out_dir / "cmake";
    const CompilerCommand compiler = split_compiler(toolchain.cxx);
    std::vector<std::string> flags = compiler.flags;
    if (const std::optional<std::string> extra = env_value("KIRSCH_CXXFLAGS")) {
        for (std::string& flag : split_words(*extra)) {
            flags.push_back(std::move(flag));
        }
    }
    std::vector<std::string> configure{
        cmake->string(),
        "-S",
        target.string(),
        "-B",
        cmake_dir.string(),
        "-G",
        "Ninja",
        "-DCMAKE_MAKE_PROGRAM=" + ninja->string(),
        std::string{"-DCMAKE_BUILD_TYPE="} + (build.release ? "Release" : "Debug"),
        "-DCMAKE_CXX_COMPILER=" + compiler.compiler,
        "-DKIRSCH_OUTPUT_DIR=" + out_dir.string(),
        "-DKIRSCH_CXXFLAGS=" + join(flags, ";"),
    };
    if (!compiler.launcher.empty()) {
        configure.push_back("-DCMAKE_CXX_COMPILER_LAUNCHER=" + compiler.launcher);
    }
    const std::filesystem::path stamp = cmake_dir / "kirsch-configure.txt";
    const std::string key = join(configure, "\n");
    std::error_code ec;
    if (read_file(stamp) != key || !std::filesystem::exists(cmake_dir / "build.ninja", ec)) {
        std::filesystem::remove_all(cmake_dir, ec);
        if (auto configured = run_step(configure, "CMake の構成に失敗した"); !configured) {
            return configured;
        }
        if (auto written = write_if_changed(stamp, key); !written) {
            return written;
        }
    }
    return run_step({cmake->string(), "--build", cmake_dir.string()},
                    "生成した C++ のビルドに失敗した");
}

} // namespace kirsch::driver
