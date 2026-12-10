// ドライバ（compiler/driver/）。C++ コンパイラを呼ぶところは tests/cases/ のスナップショット
// テストで確かめる。

#include "diag/code.hpp"
#include "diag/diagnostic.hpp"
#include "driver/add.hpp"
#include "driver/cmake_build.hpp"
#include "driver/compile.hpp"
#include "driver/manifest.hpp"
#include "driver/project.hpp"
#include "driver/toolchain.hpp"
#include "source/source_manager.hpp"

#include <catch2/catch_test_macros.hpp>
#include <unistd.h>

#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using kirsch::diag::Code;
using kirsch::diag::DiagnosticEngine;
using kirsch::source::SourceManager;

namespace {

struct Compiled {
    std::optional<std::string> cpp;
    std::vector<Code> codes;
};

// text を一時ファイルに書いて compile_to_cpp() する。
Compiled compile(std::string_view text) {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() /
        ("kirsch-driver-test-" + std::to_string(::getpid()) + ".kirsch");
    {
        std::ofstream out{path, std::ios::binary};
        out << text;
    }
    SourceManager sources;
    DiagnosticEngine diagnostics;
    Compiled result;
    if (auto program = kirsch::driver::compile_to_cpp(path.string(), sources, diagnostics)) {
        result.cpp = std::move(program->main);
    }
    for (const auto& d : diagnostics.diagnostics()) {
        result.codes.push_back(d.code);
    }
    std::filesystem::remove(path);
    return result;
}

} // namespace

TEST_CASE("driver: split_words", "[driver]") {
    using kirsch::driver::split_words;
    CHECK(split_words("").empty());
    CHECK(split_words("  \t ").empty());
    CHECK(split_words("clang++") == std::vector<std::string>{"clang++"});
    CHECK(split_words("  ccache   clang++\t-Wall ") ==
          std::vector<std::string>{"ccache", "clang++", "-Wall"});
}

TEST_CASE("driver: compile_to_cpp accepts void main and int main", "[driver]") {
    const Compiled v = compile("void main() { println(1); }");
    CHECK(v.codes.empty());
    REQUIRE(v.cpp.has_value());
    CHECK(v.cpp.value_or("").contains("int main() {"));

    const Compiled i = compile("int main() { return 0; }");
    CHECK(i.codes.empty());
    CHECK(i.cpp.has_value());

    const Compiled i32 = compile("i32 main() { return 0; }");
    CHECK(i32.codes.empty());
    CHECK(i32.cpp.has_value());
}

TEST_CASE("driver: compile_to_cpp checks the entry point", "[driver]") {
    const Compiled missing = compile("void helper() { }");
    CHECK_FALSE(missing.cpp.has_value());
    CHECK(missing.codes == std::vector<Code>{Code::MissingMain});

    const Compiled wrong_type = compile("i64 main() { return 0; }");
    CHECK_FALSE(wrong_type.cpp.has_value());
    CHECK(wrong_type.codes == std::vector<Code>{Code::InvalidMain});

    const Compiled params = compile("void main(int a) { }");
    CHECK_FALSE(params.cpp.has_value());
    CHECK(params.codes == std::vector<Code>{Code::InvalidMain});
}

TEST_CASE("driver: compile_to_cpp stops on errors", "[driver]") {
    const Compiled type_error = compile("void main() { i64 x = 1; i32 y = x; }");
    CHECK_FALSE(type_error.cpp.has_value());
    CHECK(type_error.codes == std::vector<Code>{Code::TypeMismatch});

    // 意味解析のエラーがあれば、入口の検査はしない（E0003 を重ねて出さない）
    const Compiled no_main_with_error = compile("void f() { undefined(); }");
    CHECK(no_main_with_error.codes == std::vector<Code>{Code::UndefinedName});

    SourceManager sources;
    DiagnosticEngine diagnostics;
    CHECK_FALSE(kirsch::driver::compile_to_cpp("/nonexistent/file.kirsch", sources, diagnostics));
    REQUIRE(diagnostics.diagnostics().size() == 1);
    CHECK(diagnostics.diagnostics().front().code == Code::CannotReadFile);
}

TEST_CASE("driver: create_project", "[driver]") {
    namespace fs = std::filesystem;
    const fs::path dir =
        fs::temp_directory_path() / ("kirsch-new-test-" + std::to_string(::getpid())) / "myapp";
    fs::remove_all(dir.parent_path());
    REQUIRE(kirsch::driver::create_project(dir, "myapp").has_value());
    CHECK(fs::is_regular_file(dir / ".gitignore"));
    // 作った kirsch.toml は読めて、main.kirsch はそのままコンパイルできる
    SourceManager sources;
    DiagnosticEngine diagnostics;
    const auto manifest = kirsch::driver::load_manifest(dir / "kirsch.toml", sources, diagnostics);
    REQUIRE(manifest.has_value());
    CHECK(manifest->name == "myapp");
    CHECK(manifest->version == "0.1.0");
    CHECK(
        kirsch::driver::compile_to_cpp((dir / "src" / "main.kirsch").string(), sources, diagnostics)
            .has_value());
    // 空でないディレクトリには作らない。名前が正しくなければ作らない
    const auto again = kirsch::driver::create_project(dir, "myapp");
    REQUIRE_FALSE(again.has_value());
    CHECK(again.error().code == Code::CannotCreateProject);
    const auto bad = kirsch::driver::create_project(dir.parent_path() / "x", "My-App");
    REQUIRE_FALSE(bad.has_value());
    CHECK(bad.error().code == Code::CannotCreateProject);
    CHECK_FALSE(fs::exists(dir.parent_path() / "x"));
    fs::remove_all(dir.parent_path());
}

TEST_CASE("driver: compile_program_files splits modules", "[driver]") {
    const std::filesystem::path src =
        std::filesystem::path{KIRSCH_SOURCE_DIR} / "tests" / "projects" / "modules" / "src";
    const std::vector<kirsch::driver::Package> packages{
        {.name = "modules", .src_dir = src, .dependencies = {}},
    };
    SourceManager sources;
    DiagnosticEngine diagnostics;
    const auto files =
        kirsch::driver::compile_program_files(packages, src / "main.kirsch", sources, diagnostics);
    REQUIRE(files);
    std::vector<std::string> paths;
    for (const auto& f : *files) {
        paths.push_back(f.path);
    }
    CHECK(paths == std::vector<std::string>{"main.hpp", "main.cpp", "geometry/vec.hpp",
                                            "geometry/vec.cpp", "util/text.hpp", "util/text.cpp"});
}

TEST_CASE("driver: generate_cmake_lists", "[driver]") {
    const std::string text = kirsch::driver::generate_cmake_lists({
        .name = "test",
        .sources = {"main.cpp", "geometry/vec.cpp"},
        .runtime_include = "/opt/my \"kirsch\"/include",
    });
    CHECK(text.contains("project(kirsch_test LANGUAGES CXX)"));
    // パッケージの名前が CMake の予約した名前（test など）でもよいように、ターゲットの名前は固定
    CHECK(text.contains("add_executable(kirsch_program\n    \"gen/main.cpp\"\n    "
                        "\"gen/geometry/vec.cpp\"\n)"));
    CHECK(text.contains("OUTPUT_NAME \"test\""));
    CHECK(text.contains(R"("/opt/my \"kirsch\"/include")"));
    CHECK(text.contains("-fno-exceptions"));
    // C++ との連携がなければ、例外を有効にするファイルも vcpkg もない
    CHECK_FALSE(text.contains("-fexceptions"));
    CHECK_FALSE(text.contains("vcpkg"));
}

TEST_CASE("driver: generate_cmake_lists with C++", "[driver]") {
    const std::string text = kirsch::driver::generate_cmake_lists({
        .name = "app",
        .sources = {"main.cpp", "main.bridge.cpp"},
        .runtime_include = "/rt",
        .exception_sources = {"main.bridge.cpp"},
        .cpp_sources = {"/p/src/helper.cpp"},
        .include_dirs = {"/p/src"},
        .vcpkg_ports = {"fmt", "zlib"},
    });
    CHECK(text.contains("\"gen/main.bridge.cpp\"\n    \"/p/src/helper.cpp\"\n)"));
    CHECK(text.contains("\"/rt\"\n    \"/p/src\"\n)"));
    CHECK(text.contains("set_source_files_properties(\n    \"gen/main.bridge.cpp\"\n    "
                        "\"/p/src/helper.cpp\"\n    PROPERTIES COMPILE_OPTIONS -fexceptions"));
    CHECK(text.contains("foreach(kirsch_port IN ITEMS \"fmt\" \"zlib\")"));
    CHECK(text.contains("target_link_libraries\\\\(main PRIVATE ([^)]*)\\\\)"));
}

TEST_CASE("driver: insert_into_section for kirsch add", "[driver]") {
    using kirsch::driver::insert_into_section;
    // 表の最後のキーの後ろ（後ろの空行・コメント・次の表の前）に足す
    CHECK(insert_into_section("[package]\nname = \"a\"\n\n[cpp.dependencies] # C++\nfmt = \"1\"\n\n"
                              "# 次\n[build]\n",
                              "cpp.dependencies", "zlib = \"*\"") ==
          "[package]\nname = \"a\"\n\n[cpp.dependencies] # C++\nfmt = \"1\"\nzlib = \"*\"\n\n"
          "# 次\n[build]\n");
    // 表が空なら見出しの直後
    CHECK(insert_into_section("[dependencies]\n[build]\n", "dependencies", "x = 1") ==
          "[dependencies]\nx = 1\n[build]\n");
    // 表がなければ終わりに作る（最後の改行がなくても）
    CHECK(insert_into_section("[package]\nname = \"a\"", "dependencies", "x = 1") ==
          "[package]\nname = \"a\"\n\n[dependencies]\nx = 1\n");
    // 最後の行が表のキーで、改行がない
    CHECK(insert_into_section("[dependencies]\na = 1", "dependencies", "b = 2") ==
          "[dependencies]\na = 1\nb = 2\n");
    // `[cpp]` は `[cpp.dependencies]` ではない
    CHECK(insert_into_section("[cpp]\n", "cpp.dependencies", "fmt = \"*\"") ==
          "[cpp]\n\n[cpp.dependencies]\nfmt = \"*\"\n");
}

TEST_CASE("driver: build state round-trips", "[driver]") {
    using kirsch::driver::BuildState;
    BuildState state;
    state.inputs = 0x0123456789abcdefULL;
    state.files.emplace("main.cpp", 1);
    state.files.emplace("geometry/vec.hpp", 0xffffffffffffffffULL);
    const std::string text = kirsch::driver::format_state(state);
    CHECK(text == "0123456789abcdef :inputs\n"
                  "ffffffffffffffff geometry/vec.hpp\n"
                  "0000000000000001 main.cpp\n");
    const BuildState parsed = kirsch::driver::parse_state(text + "broken line\nzz main.hpp\n");
    CHECK(parsed.inputs == state.inputs);
    CHECK(parsed.files == state.files);

    // 例外を有効にしてコンパイルするファイル
    state.exceptions.insert("main.cpp");
    const BuildState with_exceptions =
        kirsch::driver::parse_state(kirsch::driver::format_state(state));
    CHECK(with_exceptions.files == state.files);
    CHECK(with_exceptions.exceptions == state.exceptions);
    CHECK_FALSE(kirsch::driver::parse_state("").inputs);
}

TEST_CASE("driver: hash_inputs detects changes to .kirsch files", "[driver]") {
    const std::filesystem::path dir =
        std::filesystem::temp_directory_path() / ("kirsch-hash-test-" + std::to_string(::getpid()));
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir / "src" / "a");
    const auto write = [](const std::filesystem::path& path, std::string_view text) {
        std::ofstream{path, std::ios::binary} << text;
    };
    write(dir / "kirsch.toml", "[package]\nname = \"x\"\nversion = \"0.1.0\"\n");
    write(dir / "src" / "main.kirsch", "void main() {}\n");
    write(dir / "src" / "a" / "b.kirsch", "public int f() => 1;\n");
    const kirsch::driver::ProjectBuild build{
        .root = dir,
        .name = "x",
        .release = false,
        .source_dirs = {dir / "src"},
        .target_dir = {},
        .vcpkg = std::nullopt,
    };
    const auto first = kirsch::driver::hash_inputs(build);
    REQUIRE(first);
    CHECK(kirsch::driver::hash_inputs(build) == first);
    // .kirsch 以外のファイルは見ない
    write(dir / "src" / "notes.txt", "memo");
    CHECK(kirsch::driver::hash_inputs(build) == first);
    write(dir / "src" / "a" / "b.kirsch", "public int f() => 2;\n");
    const auto second = kirsch::driver::hash_inputs(build);
    CHECK(second != first);
    write(dir / "kirsch.toml", "[package]\nname = \"y\"\nversion = \"0.1.0\"\n");
    CHECK(kirsch::driver::hash_inputs(build) != second);
    std::filesystem::remove_all(dir);
}
