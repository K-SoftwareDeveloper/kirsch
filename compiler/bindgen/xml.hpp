#pragma once

// bindgen が Vulkan の仕様の XML（vk.xml）を読むための、小さな XML の読み取り。
//
// 要素・属性・文字（`&lt;` などの実体参照を戻す）だけを扱う。コメント・`<?...?>`・`<!...>` は
// 読み飛ばす。名前空間・DTD・CDATA は扱わない（vk.xml は使っていない）。

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kirsch::bindgen::xml {

struct Element;

// 要素の中身の 1 つ（文字か、子の要素）。
struct Node {
    std::string text;
    std::unique_ptr<Element> element;
};

struct Element {
    std::string name;
    std::vector<std::pair<std::string, std::string>> attributes;
    std::vector<Node> children;

    // 属性の値（なければ nullopt）。
    [[nodiscard]] std::optional<std::string_view> attr(std::string_view key) const;
    // 名前が name の子の要素（最初のもの）。なければ nullptr。
    [[nodiscard]] const Element* child(std::string_view child_name) const;
    // 名前が name の子の要素すべて。
    [[nodiscard]] std::vector<const Element*> children_named(std::string_view child_name) const;
    // 中の文字すべて（子の要素の中も。タグは除く）。
    [[nodiscard]] std::string text() const;
};

// XML の文書を読む。読めなければ、理由と行を書いた文字列を返す。
struct ParseResult {
    std::unique_ptr<Element> root;
    std::string error;
};

[[nodiscard]] ParseResult parse(std::string_view source);

} // namespace kirsch::bindgen::xml
