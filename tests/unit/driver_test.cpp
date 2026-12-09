// ドライバ（compiler/driver/）。C++ コンパイラを呼ぶところは tests/cases/ のスナップショット
// テストで確かめる。

#include "diag/code.hpp"
#include "diag/diagnostic.hpp"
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
    const std::filesystem::path path = std::filesystem::temp_directory_path() /
                                       ("kirsch-driver-test-" + std::to_string(::getpid()) + ".ks");
    {
        std::ofstream out{path, std::ios::binary};
        out << text;
    }
    SourceManager sources;
    DiagnosticEngine diagnostics;
    Compiled result;
    result.cpp = kirsch::driver::compile_to_cpp(path.string(), sources, diagnostics);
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
    CHECK_FALSE(kirsch::driver::compile_to_cpp("/nonexistent/file.ks", sources, diagnostics));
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
    // 作った kirsch.toml は読めて、main.ks はそのままコンパイルできる
    SourceManager sources;
    DiagnosticEngine diagnostics;
    const auto manifest = kirsch::driver::load_manifest(dir / "kirsch.toml", sources, diagnostics);
    REQUIRE(manifest.has_value());
    CHECK(manifest->name == "myapp");
    CHECK(manifest->version == "0.1.0");
    CHECK(kirsch::driver::compile_to_cpp((dir / "src" / "main.ks").string(), sources, diagnostics)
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
    SourceManager sources;
    DiagnosticEngine diagnostics;
    const auto files =
        kirsch::driver::compile_program_files(src / "main.ks", src, sources, diagnostics);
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
}
