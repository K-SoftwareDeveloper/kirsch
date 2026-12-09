#include "lsp/json_rpc.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstddef>
#include <istream>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <system_error>

namespace kirsch::lsp {
namespace {

// ヘッダ名を大文字・小文字を区別せずに比べる（ASCII だけ）。
bool equals_ignore_case(std::string_view a, std::string_view b) {
    return std::ranges::equal(a, b, [](char x, char y) {
        return std::tolower(static_cast<unsigned char>(x)) ==
               std::tolower(static_cast<unsigned char>(y));
    });
}

std::string_view trim(std::string_view text) {
    const auto first = text.find_first_not_of(" \t");
    if (first == std::string_view::npos) {
        return {};
    }
    const auto last = text.find_last_not_of(" \t");
    return text.substr(first, last - first + 1);
}

// "1234" を数にする。数でない、上限を超えるときは nullopt。
std::optional<std::uint32_t> parse_length(std::string_view text) {
    const std::string digits{text};
    std::uint32_t value = 0;
    const char* end = digits.data() + digits.size();
    const auto [ptr, ec] = std::from_chars(digits.data(), end, value);
    if (ec != std::errc{} || ptr != end || digits.empty() || value > kMaxMessageSize) {
        return std::nullopt;
    }
    return value;
}

} // namespace

std::expected<std::string, ReadError> read_message(std::istream& in) {
    std::optional<std::uint32_t> length;
    bool read_any = false;
    std::string line;
    while (true) {
        if (!std::getline(in, line)) {
            // ヘッダを 1 行も読まないうちに終わったなら、正常な終わり
            return std::unexpected(read_any ? ReadError::BadHeader : ReadError::EndOfInput);
        }
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty()) {
            if (!read_any) {
                // メッセージの間の余分な空行は読み飛ばす
                continue;
            }
            break;
        }
        read_any = true;
        const auto colon = line.find(':');
        if (colon == std::string::npos) {
            return std::unexpected(ReadError::BadHeader);
        }
        const std::string_view name = trim(std::string_view{line}.substr(0, colon));
        const std::string_view value = trim(std::string_view{line}.substr(colon + 1));
        if (equals_ignore_case(name, "Content-Length")) {
            length = parse_length(value);
            if (!length) {
                return std::unexpected(ReadError::BadHeader);
            }
        }
    }
    if (!length) {
        return std::unexpected(ReadError::BadHeader);
    }
    std::string body(*length, '\0');
    in.read(body.data(), static_cast<std::streamsize>(body.size()));
    if (static_cast<std::size_t>(in.gcount()) != body.size()) {
        return std::unexpected(ReadError::BadHeader);
    }
    return body;
}

void write_message(std::ostream& out, std::string_view body) {
    out << "Content-Length: " << body.size() << "\r\n\r\n";
    out.write(body.data(), static_cast<std::streamsize>(body.size()));
    out.flush();
}

} // namespace kirsch::lsp
