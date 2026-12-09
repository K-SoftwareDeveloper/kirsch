#include "lsp/position.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string_view>

namespace kirsch::lsp {
namespace {

// UTF-8 の先頭バイトから、その文字のバイト数。続きのバイト（10xxxxxx）なら 0。
std::uint32_t utf8_length(unsigned char lead) {
    if (lead < 0x80U) {
        return 1;
    }
    if ((lead & 0xC0U) == 0x80U) {
        return 0;
    }
    if (lead < 0xE0U) {
        return 2;
    }
    if (lead < 0xF0U) {
        return 3;
    }
    return 4;
}

// length バイトの文字が、encoding で何単位になるか。
std::uint32_t code_units(std::uint32_t length, PositionEncoding encoding) {
    if (encoding == PositionEncoding::Utf8) {
        return length;
    }
    // UTF-16: U+10000 以上（UTF-8 で 4 バイト）はサロゲートペアで 2 単位
    return length == 4 ? 2 : 1;
}

} // namespace

LineIndex::LineIndex(std::string_view text) : text_(text) {
    line_starts_.push_back(0);
    for (std::size_t i = 0; i < text.size(); ++i) {
        const std::string_view rest = text.substr(i);
        if (rest.starts_with("\r\n")) {
            ++i;
        } else if (!rest.starts_with('\n') && !rest.starts_with('\r')) {
            continue;
        }
        line_starts_.push_back(static_cast<std::uint32_t>(i + 1));
    }
}

std::uint32_t LineIndex::line_start(std::uint32_t line) const {
    return *std::next(line_starts_.begin(), line);
}

std::string_view LineIndex::line_text(std::uint32_t line) const {
    const std::uint32_t begin = line_start(line);
    const std::uint32_t end =
        line + 1 < line_count() ? line_start(line + 1) : static_cast<std::uint32_t>(text_.size());
    std::string_view result = text_.substr(begin, end - begin);
    // 改行（"\n"、"\r\n"、"\r"）を除く
    if (result.ends_with('\n')) {
        result.remove_suffix(1);
    }
    if (result.ends_with('\r')) {
        result.remove_suffix(1);
    }
    return result;
}

Position LineIndex::position(std::uint32_t offset, PositionEncoding encoding) const {
    offset = std::min(offset, static_cast<std::uint32_t>(text_.size()));
    // offset を含む行: 先頭が offset 以下の最後の行
    const auto it = std::ranges::upper_bound(line_starts_, offset);
    const auto line = static_cast<std::uint32_t>(std::distance(line_starts_.begin(), it) - 1);
    const std::string_view text = line_text(line);
    const std::uint32_t column_bytes =
        std::min(offset - line_start(line), static_cast<std::uint32_t>(text.size()));

    std::uint32_t character = 0;
    std::uint32_t i = 0;
    while (i < column_bytes) {
        const std::uint32_t length =
            utf8_length(static_cast<unsigned char>(text.substr(i).front()));
        if (length == 0 || i + length > column_bytes) {
            // 文字の途中（offset がマルチバイト文字の中を指している）
            break;
        }
        character += code_units(length, encoding);
        i += length;
    }
    return {.line = line, .character = character};
}

std::uint32_t LineIndex::offset(Position position, PositionEncoding encoding) const {
    if (position.line >= line_count()) {
        return static_cast<std::uint32_t>(text_.size());
    }
    const std::string_view text = line_text(position.line);
    std::uint32_t character = 0;
    std::uint32_t i = 0;
    while (i < text.size()) {
        const std::uint32_t length =
            utf8_length(static_cast<unsigned char>(text.substr(i).front()));
        const std::uint32_t units = code_units(length, encoding);
        if (character + units > position.character) {
            break;
        }
        character += units;
        i += length;
    }
    return line_start(position.line) + i;
}

} // namespace kirsch::lsp
