#include "source/source_manager.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

using Catch::Matchers::ContainsSubstring;
using kirsch::source::FileId;
using kirsch::source::LineColumn;
using kirsch::source::LoadError;
using kirsch::source::SourceFile;
using kirsch::source::SourceManager;
using kirsch::source::validate_utf8;

namespace {

// テストの間だけ存在する一時ファイル。
class TempFile {
public:
    explicit TempFile(std::string_view name, std::string_view contents)
        : path_{std::filesystem::temp_directory_path() / name} {
        std::ofstream out{path_, std::ios::binary};
        out << contents;
    }

    TempFile(const TempFile&) = delete;
    TempFile& operator=(const TempFile&) = delete;
    TempFile(TempFile&&) = delete;
    TempFile& operator=(TempFile&&) = delete;

    ~TempFile() {
        std::error_code ec;
        std::filesystem::remove(path_, ec);
    }

    [[nodiscard]] std::string path() const { return path_.string(); }

private:
    std::filesystem::path path_;
};

// add_file() して、登録したファイルを返す。
// （参照を返す関数に std::string の一時オブジェクトを渡すと GCC の -Wdangling-reference が
// 誤検知するので、文字列は const char* で受け取る）
const SourceFile& add(SourceManager& sm, const char* text) {
    const auto id = sm.add_file("test.kirsch", text);
    REQUIRE(id.has_value());
    return sm.file(*id);
}

LineColumn lc(std::uint32_t line, std::uint32_t column) {
    return {.line = line, .column = column};
}

} // namespace

TEST_CASE("登録したファイルには登録順に番号が付く", "[source]") {
    SourceManager sm;
    const auto a = sm.add_file("a.kirsch", "a");
    const auto b = sm.add_file("b.kirsch", "b");
    REQUIRE(a.has_value());
    REQUIRE(b.has_value());
    CHECK(*a == FileId{0});
    CHECK(*b == FileId{1});
    CHECK(sm.file_count() == 2);
    CHECK(sm.file(*a).path() == "a.kirsch");
    CHECK(sm.file(*b).text() == "b");
    CHECK(sm.file(*b).id() == *b);
}

TEST_CASE("ファイルを登録しても前に登録したファイルの内容は動かない", "[source]") {
    SourceManager sm;
    const std::string_view first = add(sm, "fn main() {}").text();
    for (int i = 0; i < 100; ++i) {
        REQUIRE(sm.add_file("x.kirsch", std::string(1000, 'x')).has_value());
    }
    CHECK(first == "fn main() {}");
    CHECK(sm.file(FileId{0}).text().data() == first.data());
}

TEST_CASE("行の数え方", "[source]") {
    SourceManager sm;
    CHECK(add(sm, "").line_count() == 1);
    CHECK(add(sm, "a").line_count() == 1);
    CHECK(add(sm, "a\n").line_count() == 2);
    CHECK(add(sm, "a\nb").line_count() == 2);
    CHECK(add(sm, "a\r\nb\r\n").line_count() == 3);
    CHECK(add(sm, "\n\n").line_count() == 3);
    // 単独の '\r' は改行ではない
    CHECK(add(sm, "a\rb").line_count() == 1);
}

TEST_CASE("オフセットから行・列を求める", "[source]") {
    SourceManager sm;
    const SourceFile& f = add(sm, "ab\ncd\r\n\nef");
    //                             0123 456 7 89
    CHECK(f.line_column(0) == lc(1, 1));
    CHECK(f.line_column(1) == lc(1, 2));
    CHECK(f.line_column(2) == lc(1, 3)); // 1 行目の '\n'
    CHECK(f.line_column(3) == lc(2, 1));
    CHECK(f.line_column(5) == lc(2, 3)); // '\r'
    CHECK(f.line_column(6) == lc(2, 4)); // '\n'
    CHECK(f.line_column(7) == lc(3, 1)); // 空の行
    CHECK(f.line_column(8) == lc(4, 1));
    CHECK(f.line_column(9) == lc(4, 2));
    CHECK(f.line_column(10) == lc(4, 3)); // ファイルの終わり
}

TEST_CASE("最後が改行のファイルの終わりは空の最終行の 1 列目", "[source]") {
    SourceManager sm;
    const SourceFile& f = add(sm, "a\n");
    CHECK(f.line_column(2) == lc(2, 1));
    CHECK(add(sm, "").line_column(0) == lc(1, 1));
}

TEST_CASE("列はコードポイント単位で数える", "[source]") {
    SourceManager sm;
    // "é" は 2 バイト、"日" と "本" は 3 バイト、"😀" は 4 バイト
    const SourceFile& f = add(sm, "\xC3\xA9\xE6\x97\xA5\xE6\x9C\xAC\xF0\x9F\x98\x80x\n\tb");
    CHECK(f.line_column(0) == lc(1, 1));
    CHECK(f.line_column(2) == lc(1, 2));  // 日
    CHECK(f.line_column(5) == lc(1, 3));  // 本
    CHECK(f.line_column(8) == lc(1, 4));  // 😀
    CHECK(f.line_column(12) == lc(1, 5)); // x
    // マルチバイト文字の途中はその文字の位置
    CHECK(f.line_column(3) == lc(1, 3));
    CHECK(f.line_column(10) == lc(1, 5));
    // タブは 1 文字
    CHECK(f.line_column(15) == lc(2, 2));
}

TEST_CASE("行の内容には改行を含まない", "[source]") {
    SourceManager sm;
    const SourceFile& f = add(sm, "ab\ncd\r\n\nef\r");
    CHECK(f.line_text(1) == "ab");
    CHECK(f.line_text(2) == "cd");
    CHECK(f.line_text(3).empty());
    CHECK(f.line_text(4) == "ef\r"); // 改行の付かない '\r' は内容の一部
    CHECK(f.line_start(1) == 0);
    CHECK(f.line_start(2) == 3);
    CHECK(f.line_start(4) == 8);

    const SourceFile& g = add(sm, "a\n");
    CHECK(g.line_text(1) == "a");
    CHECK(g.line_text(2).empty());
}

TEST_CASE("先頭の BOM は取り除く", "[source]") {
    SourceManager sm;
    const SourceFile& f = add(sm, "\xEF\xBB\xBFprintln");
    CHECK(f.text() == "println");
    CHECK(f.line_column(0) == lc(1, 1));
    // 先頭以外の BOM はそのまま（U+FEFF という文字として扱う）
    CHECK(add(sm, "a\xEF\xBB\xBF").text() == "a\xEF\xBB\xBF");
}

TEST_CASE("UTF-8 として正しくない内容は登録しない", "[source]") {
    SourceManager sm;
    const auto result = sm.add_file("bad.kirsch", "ok\nx\xE6\x97y");
    REQUIRE_FALSE(result.has_value());
    CHECK(result.error().kind == LoadError::Kind::InvalidUtf8);
    CHECK_THAT(result.error().message, ContainsSubstring("bad.kirsch:2:2"));
    CHECK_THAT(result.error().message, ContainsSubstring("0xE6"));
    CHECK(sm.file_count() == 0);
}

TEST_CASE("validate_utf8", "[source]") {
    SECTION("正しい並び") {
        CHECK(validate_utf8("").has_value());
        CHECK(validate_utf8("hello").has_value());
        CHECK(validate_utf8("\xC2\x80").has_value());         // U+0080
        CHECK(validate_utf8("\xDF\xBF").has_value());         // U+07FF
        CHECK(validate_utf8("\xE0\xA0\x80").has_value());     // U+0800
        CHECK(validate_utf8("\xED\x9F\xBF").has_value());     // U+D7FF
        CHECK(validate_utf8("\xEE\x80\x80").has_value());     // U+E000
        CHECK(validate_utf8("\xEF\xBF\xBF").has_value());     // U+FFFF
        CHECK(validate_utf8("\xF0\x90\x80\x80").has_value()); // U+10000
        CHECK(validate_utf8("\xF4\x8F\xBF\xBF").has_value()); // U+10FFFF
        CHECK(validate_utf8(std::string_view{"a\0b", 3}).has_value());
    }
    SECTION("不正な並びは、その先頭のオフセットを返す") {
        CHECK(validate_utf8("ab\x80").error() == 2);           // 先頭に後続バイト
        CHECK(validate_utf8("\xC0\x80").error() == 0);         // 冗長な表現
        CHECK(validate_utf8("\xC1\xBF").error() == 0);         // 冗長な表現
        CHECK(validate_utf8("\xE0\x9F\xBF").error() == 0);     // 冗長な表現
        CHECK(validate_utf8("\xF0\x8F\xBF\xBF").error() == 0); // 冗長な表現
        CHECK(validate_utf8("\xED\xA0\x80").error() == 0);     // サロゲート U+D800
        CHECK(validate_utf8("\xF4\x90\x80\x80").error() == 0); // U+110000
        CHECK(validate_utf8("\xF5\x80\x80\x80").error() == 0);
        CHECK(validate_utf8("\xFF").error() == 0);
        CHECK(validate_utf8("a\xE6\x97").error() == 1); // 途中で終わる
        CHECK(validate_utf8("\xE6x\xA5").error() == 0); // 後続バイトでない
    }
}

TEST_CASE("ファイルを読み込む", "[source]") {
    const TempFile tmp{"kirsch_source_manager_test.kirsch", "\xEF\xBB\xBF"
                                                            "fn main() {\r\n}\n"};
    SourceManager sm;
    const auto id = sm.load_file(tmp.path());
    REQUIRE(id.has_value());
    const SourceFile& f = sm.file(*id);
    CHECK(f.path() == tmp.path());
    CHECK(f.text() == "fn main() {\r\n}\n");
    CHECK(f.line_count() == 3);
    CHECK(f.line_text(1) == "fn main() {");
}

TEST_CASE("読み込めないファイル", "[source]") {
    SourceManager sm;

    SECTION("存在しない") {
        const auto result = sm.load_file("/nonexistent/kirsch/no_such_file.kirsch");
        REQUIRE_FALSE(result.has_value());
        CHECK(result.error().kind == LoadError::Kind::CannotOpen);
        CHECK_THAT(result.error().message, ContainsSubstring("no_such_file.kirsch"));
    }
    SECTION("ディレクトリ") {
        const auto result = sm.load_file(std::filesystem::temp_directory_path().string());
        REQUIRE_FALSE(result.has_value());
        CHECK(result.error().kind == LoadError::Kind::CannotOpen);
    }
    SECTION("UTF-8 でない") {
        const TempFile tmp{"kirsch_source_manager_test_bad.kirsch",
                           "\x82\xA0"}; // Shift_JIS の「あ」
        const auto result = sm.load_file(tmp.path());
        REQUIRE_FALSE(result.has_value());
        CHECK(result.error().kind == LoadError::Kind::InvalidUtf8);
        CHECK_THAT(result.error().message, ContainsSubstring(":1:1"));
    }
    CHECK(sm.file_count() == 0);
}
