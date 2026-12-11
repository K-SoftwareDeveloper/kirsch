#include "bindgen/xml.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdint>
#include <format>

namespace kirsch::bindgen::xml {

std::optional<std::string_view> Element::attr(std::string_view key) const {
    for (const auto& [k, v] : attributes) {
        if (k == key) {
            return v;
        }
    }
    return std::nullopt;
}

const Element* Element::child(std::string_view child_name) const {
    for (const Node& n : children) {
        if (n.element && n.element->name == child_name) {
            return n.element.get();
        }
    }
    return nullptr;
}

std::vector<const Element*> Element::children_named(std::string_view child_name) const {
    std::vector<const Element*> out;
    for (const Node& n : children) {
        if (n.element && n.element->name == child_name) {
            out.push_back(n.element.get());
        }
    }
    return out;
}

std::string Element::text() const {
    std::string out;
    for (const Node& n : children) {
        out += n.element ? n.element->text() : n.text;
    }
    return out;
}

namespace {

class Parser {
public:
    explicit Parser(std::string_view s) : s_(s) {}

    ParseResult run() {
        ParseResult result;
        skip_misc();
        if (!error_.empty()) {
            result.error = error_;
            return result;
        }
        if (at_end() || peek() != '<') {
            result.error = fail("the root element is missing");
            return result;
        }
        result.root = element();
        if (error_.empty()) {
            skip_misc();
            if (error_.empty() && !at_end()) {
                error_ = fail("unexpected text after the root element");
            }
        }
        if (!error_.empty()) {
            result.root.reset();
            result.error = error_;
        }
        return result;
    }

private:
    std::string_view s_;
    std::size_t i_ = 0;
    std::string error_;

    [[nodiscard]] bool at_end() const { return i_ >= s_.size(); }

    [[nodiscard]] char peek() const { return s_.at(i_); }

    [[nodiscard]] bool starts(std::string_view p) const { return s_.substr(i_).starts_with(p); }

    std::string fail(std::string_view message) const {
        const auto line =
            1 + std::count(s_.begin(),
                           s_.begin() + static_cast<std::ptrdiff_t>(std::min(i_, s_.size())), '\n');
        return std::format("line {}: {}", line, message);
    }

    void skip_space() {
        while (!at_end() && std::isspace(static_cast<unsigned char>(peek())) != 0) {
            ++i_;
        }
    }

    // `close` までを読み飛ばす（見つからなければ誤り）。
    void skip_past(std::string_view close) {
        const std::size_t at = s_.find(close, i_);
        if (at == std::string_view::npos) {
            error_ = fail(std::format("`{}` is missing", close));
            i_ = s_.size();
            return;
        }
        i_ = at + close.size();
    }

    // 要素の外の空白・コメント・`<?...?>`・`<!...>`。
    void skip_misc() {
        while (error_.empty()) {
            skip_space();
            if (starts("<!--")) {
                skip_past("-->");
            } else if (starts("<?")) {
                skip_past("?>");
            } else if (starts("<!")) {
                skip_past(">");
            } else {
                return;
            }
        }
    }

    std::string name() {
        const std::size_t begin = i_;
        while (!at_end()) {
            const char c = peek();
            if (std::isalnum(static_cast<unsigned char>(c)) == 0 && c != '_' && c != '-' &&
                c != '.' && c != ':') {
                break;
            }
            ++i_;
        }
        if (begin == i_) {
            error_ = fail("a name is expected");
        }
        return std::string{s_.substr(begin, i_ - begin)};
    }

    // `&lt;` などを戻す。
    static std::string decode(std::string_view raw) {
        std::string out;
        out.reserve(raw.size());
        for (std::size_t k = 0; k < raw.size(); ++k) {
            if (raw.at(k) != '&') {
                out += raw.at(k);
                continue;
            }
            const std::size_t end = raw.find(';', k);
            if (end == std::string_view::npos) {
                out += '&';
                continue;
            }
            const std::string_view entity = raw.substr(k + 1, end - k - 1);
            if (entity == "lt") {
                out += '<';
            } else if (entity == "gt") {
                out += '>';
            } else if (entity == "amp") {
                out += '&';
            } else if (entity == "quot") {
                out += '"';
            } else if (entity == "apos") {
                out += '\'';
            } else if (entity.starts_with('#')) {
                const bool hex = entity.size() > 1 && (entity.at(1) == 'x' || entity.at(1) == 'X');
                const std::string_view digits = entity.substr(hex ? 2 : 1);
                std::uint32_t code = 0;
                std::from_chars(digits.data(), digits.data() + digits.size(), code, hex ? 16 : 10);
                // UTF-8 にする
                if (code < 0x80) {
                    out += static_cast<char>(code);
                } else if (code < 0x800) {
                    out += static_cast<char>(0xC0U | (code >> 6U));
                    out += static_cast<char>(0x80U | (code & 0x3FU));
                } else if (code < 0x10000) {
                    out += static_cast<char>(0xE0U | (code >> 12U));
                    out += static_cast<char>(0x80U | ((code >> 6U) & 0x3FU));
                    out += static_cast<char>(0x80U | (code & 0x3FU));
                } else {
                    out += static_cast<char>(0xF0U | (code >> 18U));
                    out += static_cast<char>(0x80U | ((code >> 12U) & 0x3FU));
                    out += static_cast<char>(0x80U | ((code >> 6U) & 0x3FU));
                    out += static_cast<char>(0x80U | (code & 0x3FU));
                }
            } else {
                out += raw.substr(k, end - k + 1); // 知らない実体はそのまま
            }
            k = end;
        }
        return out;
    }

    // `<name attr="v" ...>...</name>` か `<name .../>`。i_ は `<` を指している。
    std::unique_ptr<Element> element() {
        auto e = std::make_unique<Element>();
        ++i_; // <
        e->name = name();
        while (error_.empty()) {
            skip_space();
            if (at_end()) {
                error_ = fail(std::format("the tag `{}` is not closed", e->name));
                return e;
            }
            if (starts("/>")) {
                i_ += 2;
                return e;
            }
            if (peek() == '>') {
                ++i_;
                break;
            }
            std::string key = name();
            skip_space();
            if (at_end() || peek() != '=') {
                error_ = fail(std::format("`=` is expected after the attribute `{}`", key));
                return e;
            }
            ++i_;
            skip_space();
            if (at_end() || (peek() != '"' && peek() != '\'')) {
                error_ = fail("a quoted attribute value is expected");
                return e;
            }
            const char quote = peek();
            ++i_;
            const std::size_t end = s_.find(quote, i_);
            if (end == std::string_view::npos) {
                error_ = fail("the attribute value is not closed");
                return e;
            }
            e->attributes.emplace_back(std::move(key), decode(s_.substr(i_, end - i_)));
            i_ = end + 1;
        }
        // 中身
        while (error_.empty()) {
            if (at_end()) {
                error_ = fail(std::format("`</{}>` is missing", e->name));
                return e;
            }
            if (starts("</")) {
                i_ += 2;
                const std::string close = name();
                skip_space();
                if (close != e->name || at_end() || peek() != '>') {
                    error_ = fail(std::format("`</{}>` is expected", e->name));
                    return e;
                }
                ++i_;
                return e;
            }
            if (starts("<!--")) {
                skip_past("-->");
            } else if (starts("<?")) {
                skip_past("?>");
            } else if (peek() == '<') {
                e->children.push_back(Node{.text = {}, .element = element()});
            } else {
                const std::size_t end = std::min(s_.find('<', i_), s_.size());
                e->children.push_back(Node{.text = decode(s_.substr(i_, end - i_)), .element = {}});
                i_ = end;
            }
        }
        return e;
    }
};

} // namespace

ParseResult parse(std::string_view source) {
    return Parser{source}.run();
}

} // namespace kirsch::bindgen::xml
