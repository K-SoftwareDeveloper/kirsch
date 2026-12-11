#include "bindgen/vk_registry.hpp"

#include "bindgen/xml.hpp"

#include <algorithm>
#include <format>
#include <optional>
#include <utility>

namespace kirsch::bindgen {

const VkCommand* VkRegistry::command(std::string_view name) const {
    const auto it = commands.find(name);
    return it == commands.end() ? nullptr : &it->second;
}

std::string_view VkRegistry::member_value(std::string_view type, std::string_view member) const {
    const auto it = values.find(type);
    if (it == values.end()) {
        return {};
    }
    const auto m = it->second.find(member);
    return m == it->second.end() ? std::string_view{} : std::string_view{m->second};
}

namespace {

// `a,b` の最初の値。
std::string_view first_item(std::string_view s) {
    return s.substr(0, s.find(','));
}

// Vulkan SC だけのもの（`api="vulkansc"`）なら false。
bool for_vulkan(const xml::Element& e) {
    const std::optional<std::string_view> api = e.attr("api");
    if (!api) {
        return true;
    }
    std::string_view rest = *api;
    while (!rest.empty()) {
        const std::string_view item = first_item(rest);
        if (item == "vulkan") {
            return true;
        }
        rest = item.size() < rest.size() ? rest.substr(item.size() + 1) : std::string_view{};
    }
    return false;
}

// `<param>const <type>T</type>* <name>p</name></param>` のような引数・メンバ。
VkParam param(const xml::Element& e) {
    VkParam p;
    if (const xml::Element* name = e.child("name")) {
        p.name = name->text();
    }
    if (const auto optional = e.attr("optional")) {
        p.optional = first_item(*optional) == "true";
    }
    if (const auto len = e.attr("len")) {
        const std::string_view first = first_item(*len);
        if (first != "null-terminated" && !first.starts_with("latexmath")) {
            p.len = std::string{first};
        }
    }
    // 型の前後の文字（`const `、`*`、`* const*`）。名前より後ろ（`[4]` など）は見ない
    for (const xml::Node& n : e.children) {
        if (n.element) {
            if (n.element->name == "name") {
                break;
            }
            continue;
        }
        p.pointers += static_cast<int>(std::ranges::count(n.text, '*'));
        if (p.pointers == 0 && n.text.contains("const")) {
            p.is_const = true;
        }
    }
    return p;
}

} // namespace

std::expected<VkRegistry, std::string> parse_vk_registry(std::string_view source) {
    const xml::ParseResult doc = xml::parse(source);
    if (!doc.root) {
        return std::unexpected{doc.error};
    }
    if (doc.root->name != "registry") {
        return std::unexpected{
            std::format("the root element is `{}`, not `registry`", doc.root->name)};
    }
    VkRegistry registry;
    if (const xml::Element* types = doc.root->child("types")) {
        for (const xml::Element* type : types->children_named("type")) {
            const auto category = type->attr("category");
            const auto name = type->attr("name");
            if (!category || !name || (*category != "struct" && *category != "union") ||
                !for_vulkan(*type)) {
                continue;
            }
            for (const xml::Element* member : type->children_named("member")) {
                const auto values = member->attr("values");
                const xml::Element* member_name = member->child("name");
                if (!values || member_name == nullptr || !for_vulkan(*member) ||
                    values->contains(',')) {
                    continue;
                }
                registry.values[std::string{*name}][member_name->text()] = std::string{*values};
            }
        }
    }
    std::vector<std::pair<std::string, std::string>> aliases;
    if (const xml::Element* commands = doc.root->child("commands")) {
        for (const xml::Element* command : commands->children_named("command")) {
            if (!for_vulkan(*command)) {
                continue;
            }
            if (const auto alias = command->attr("alias")) {
                if (const auto name = command->attr("name")) {
                    aliases.emplace_back(*name, *alias);
                }
                continue;
            }
            const xml::Element* proto = command->child("proto");
            const xml::Element* name = proto != nullptr ? proto->child("name") : nullptr;
            if (name == nullptr) {
                continue;
            }
            VkCommand cmd;
            for (const xml::Element* p : command->children_named("param")) {
                if (for_vulkan(*p)) {
                    cmd.params.push_back(param(*p));
                }
            }
            registry.commands.insert_or_assign(name->text(), std::move(cmd));
        }
    }
    for (const auto& [name, target] : aliases) {
        if (const VkCommand* cmd = registry.command(target)) {
            registry.commands.emplace(name, *cmd);
        }
    }
    return registry;
}

} // namespace kirsch::bindgen
