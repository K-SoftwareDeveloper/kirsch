#include "lsp/uri.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace kirsch::lsp {
namespace {

std::optional<int> hex_value(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return std::nullopt;
}

bool is_unreserved(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' ||
           c == '.' || c == '_' || c == '~' || c == '/';
}

} // namespace

std::optional<std::string> uri_to_path(std::string_view uri) {
    constexpr std::string_view kScheme = "file://";
    if (!uri.starts_with(kScheme)) {
        return std::nullopt;
    }
    uri.remove_prefix(kScheme.size());
    // `file:///path` のホスト部分は空。`file://localhost/path` も受け付ける
    if (uri.starts_with("localhost/")) {
        uri.remove_prefix(std::string_view{"localhost"}.size());
    }
    if (!uri.starts_with('/')) {
        return std::nullopt;
    }
    std::string path;
    path.reserve(uri.size());
    while (!uri.empty()) {
        const std::size_t percent = uri.find('%');
        path.append(uri.substr(0, percent));
        if (percent == std::string_view::npos) {
            break;
        }
        // "%XX"
        const std::string_view escape = uri.substr(percent, 3);
        if (escape.size() < 3) {
            return std::nullopt;
        }
        const auto high = hex_value(escape.substr(1, 1).front());
        const auto low = hex_value(escape.substr(2, 1).front());
        if (!high || !low) {
            return std::nullopt;
        }
        path.push_back(static_cast<char>((*high * 16) + *low));
        uri.remove_prefix(percent + 3);
    }
    return path;
}

std::string path_to_uri(std::string_view path) {
    constexpr std::string_view kHex = "0123456789ABCDEF";
    std::string uri = "file://";
    for (const char c : path) {
        if (is_unreserved(c)) {
            uri.push_back(c);
        } else {
            const auto byte = static_cast<unsigned char>(c);
            uri.push_back('%');
            uri.push_back(kHex.substr(byte >> 4U, 1).front());
            uri.push_back(kHex.substr(byte & 0x0FU, 1).front());
        }
    }
    return uri;
}

} // namespace kirsch::lsp
