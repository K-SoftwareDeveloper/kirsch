// ドライバ（compiler/driver/）。C++ コンパイラを呼ぶところは tests/cases/ のスナップショット
// テストで確かめる。

#include "diag/code.hpp"
#include "diag/diagnostic.hpp"
#include "driver/compile.hpp"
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
