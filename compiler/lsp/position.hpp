#pragma once

// LSP の位置（0 始まりの行と、行内の文字位置）と、kirsch の内部で使うバイトオフセットの変換。
//
// LSP の「文字位置」の単位はクライアントと決める（docs/tech-stack.md §5.1）。
// UTF-8 ならバイト数、UTF-16 なら UTF-16 のコード単位の数（U+10000 以上の文字は 2 つ）。
// 行の区切りは LSP の決まりに従い "\n"、"\r\n"、"\r" のどれでもよい。

#include <cstdint>
#include <string_view>
#include <vector>

namespace kirsch::lsp {

enum class PositionEncoding : std::uint8_t {
    Utf8,
    Utf16,
};

struct Position {
    std::uint32_t line = 0;
    std::uint32_t character = 0;

    friend bool operator==(const Position&, const Position&) = default;
};

struct Range {
    Position start;
    Position end;

    friend bool operator==(const Range&, const Range&) = default;
};

// テキストの各行の先頭を覚えておき、位置とオフセットを変換する。
// text は UTF-8 として正しいこと。LineIndex は text を参照するので、text より長く使わないこと。
class LineIndex {
public:
    explicit LineIndex(std::string_view text);

    // 行の数。最後の改行の後にも（空の）行が 1 つあると数える。
    [[nodiscard]] std::uint32_t line_count() const {
        return static_cast<std::uint32_t>(line_starts_.size());
    }

    // offset（0 以上 text の大きさ以下。超えたら終わりとみなす）の位置。
    // マルチバイト文字の途中を指すときは、その文字の先頭の位置。
    [[nodiscard]] Position position(std::uint32_t offset, PositionEncoding encoding) const;

    // position のオフセット。行が行の数を超えたらテキストの終わり、文字位置が行の長さを
    // 超えたら行の終わり（改行の前）、文字の途中ならその文字の先頭にする。
    [[nodiscard]] std::uint32_t offset(Position position, PositionEncoding encoding) const;

private:
    // line 行目（0 始まり、line_count() 未満）の先頭のオフセット。
    [[nodiscard]] std::uint32_t line_start(std::uint32_t line) const;

    // line 行目（0 始まり）の改行を除いた内容。
    [[nodiscard]] std::string_view line_text(std::uint32_t line) const;

    std::string_view text_;
    std::vector<std::uint32_t> line_starts_;
};

} // namespace kirsch::lsp
