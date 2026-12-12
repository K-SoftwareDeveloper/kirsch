// フォーマッタ（kirx fmt）のテスト。
#include "diag/diagnostic.hpp"
#include "format/format.hpp"
#include "source/source_manager.hpp"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>

namespace {

std::optional<std::string> format(std::string text) {
    kirx::source::SourceManager sources;
    kirx::diag::DiagnosticEngine diagnostics;
    const auto id = sources.add_file("test.kirx", std::move(text));
    REQUIRE(id);
    return kirx::format::format_source(sources.file(*id), diagnostics);
}

std::string read(const std::filesystem::path& path) {
    const std::ifstream in{path, std::ios::binary};
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
}

} // namespace

TEST_CASE("インデントを揃える", "[format]") {
    CHECK(format("void main(){\nif(true){\nprintln(1);\n}\n}") ==
          "void main() {\n    if (true) {\n        println(1);\n    }\n}\n");
    // 同じ行で開いた括弧は 1 段にまとめる
    CHECK(format("void main() {\nf(g(\n1));\n}\n") == "void main() {\n    f(g(\n        1));\n}\n");
    // 文が次の行に続く
    CHECK(format("int f() =>\n1;\n") == "int f() =>\n    1;\n");
}

TEST_CASE("複数行の引数の後は本体のインデントに戻す", "[format]") {
    const std::string input = R"(int add(int a,
            int b) {
        return a + b;
    }

struct Point {
    int x;

    int offset(int a,
              int b) const {
            return x + a + b;
        }
}
)";
    const std::string expected = R"(int add(int a,
    int b) {
    return a + b;
}

struct Point {
    int x;

    int offset(int a,
        int b) const {
        return x + a + b;
    }
}
)";
    CHECK(format(input) == expected);
    CHECK(format(expected) == expected);
}

TEST_CASE("行の中の空白を整える", "[format]") {
    CHECK(format("int add( int a,int b ){ return a+b*-1 ; }\n") ==
          "int add(int a, int b) { return a + b * -1; }\n");
    CHECK(format("void main() { auto x = f (1)[0] .y ?? 2; }\n") ==
          "void main() { auto x = f(1)[0].y ?? 2; }\n");
    // struct の値は書いたとおり。行の終わりの `{` はブロック
    CHECK(format("struct P{\nint x;\n};\nP f() => P{x: 1};\nP g() => P { x: 1 };\n") ==
          "struct P {\n    int x;\n};\nP f() => P{x: 1};\nP g() => P { x: 1 };\n");
    // 決められないもの（`<` と単項の `-`）は書いたとおり
    CHECK(format("bool f() => 1<2;\nList<int> g() => [-1];\n") ==
          "bool f() => 1<2;\nList<int> g() => [-1];\n");
    // 文字列の補間の中は詰める
    CHECK(format("string f(int x) => \"{ x }\";\n") == "string f(int x) => \"{x}\";\n");
    CHECK(format("struct V { bool operator == (V o) const => true; };\n") ==
          "struct V { bool operator==(V o) const => true; };\n");
}

TEST_CASE("空行とコメント", "[format]") {
    CHECK(format("\n\nint a() => 1;\n\n\n\nint b() => 2;\n\n") ==
          "int a() => 1;\n\nint b() => 2;\n");
    CHECK(format("void f() {\n\n    g();\n\n}\n") == "void f() {\n    g();\n}\n");
    // 行末のコメントの前の空白と、それに揃えたコメントはそのまま
    CHECK(format("void f() {\n  g();   // a\n         // b\n}\n") ==
          "void f() {\n    g();   // a\n           // b\n}\n");
    CHECK(format("/* x\n   y */\nint a()=>1;  \n") == "/* x\n   y */\nint a() => 1;\n");
}

TEST_CASE("エラーのあるファイルは整形しない", "[format]") {
    CHECK_FALSE(format("void main( {\n").has_value());
    CHECK_FALSE(format("string s = \"abc;\n").has_value());
}

TEST_CASE("サンプルは整形済みで、整形しても変わらない", "[format]") {
    const std::filesystem::path root{KIRX_SOURCE_DIR};
    for (const auto& dir : {root / "tests" / "cases", root / "tests" / "projects"}) {
        for (const auto& entry : std::filesystem::recursive_directory_iterator(dir)) {
            const std::filesystem::path& path = entry.path();
            if (path.extension() != ".kirx" || path.filename().string().starts_with("error_") ||
                path.string().contains("error_")) {
                continue;
            }
            INFO(path.string());
            const std::string text = read(path);
            CHECK(format(text) == text);
        }
    }
}
