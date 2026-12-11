#pragma once

// Vulkan の仕様の XML（vk.xml）から、C のヘッダには書かれていない情報を読む（`kirsch bindgen
// --vk-xml`。docs/spec.md §9.5）。
//
//   - struct のメンバの決まった値（`sType` の `values="VK_STRUCTURE_TYPE_..."`）
//   - 関数の引数の、省略できるか（`optional`）と配列の長さ（`len`）
//
// 型と関数の形は、今までどおりヘッダ（libclang）から読む。ここで読むのは、それに足す情報だけ。

#include <expected>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace kirsch::bindgen {

struct VkParam {
    std::string name;
    // 引数そのものを省略できる（`optional="true"`。`"false,true"` なら最初の値）
    bool optional = false;
    // 配列の長さを表すもの（`len="pCount"` の pCount。`null-terminated` などは除いた最初の値）。
    // なければ空
    std::string len;
    // ポインタの数と、指す先が const か
    int pointers = 0;
    bool is_const = false;
};

struct VkCommand {
    std::vector<VkParam> params;
};

struct VkRegistry {
    // struct の名前 → メンバの名前 → 決まった値（`VK_STRUCTURE_TYPE_...`）
    std::map<std::string, std::map<std::string, std::string, std::less<>>, std::less<>> values;
    // 関数の名前 → 引数（別名 `alias` の関数は、元の関数の引数）
    std::map<std::string, VkCommand, std::less<>> commands;

    [[nodiscard]] const VkCommand* command(std::string_view name) const;
    // struct のメンバの決まった値。なければ空。
    [[nodiscard]] std::string_view member_value(std::string_view type,
                                                std::string_view member) const;
};

// vk.xml の中身を読む。読めなければ、理由を返す。
[[nodiscard]] std::expected<VkRegistry, std::string> parse_vk_registry(std::string_view source);

} // namespace kirsch::bindgen
