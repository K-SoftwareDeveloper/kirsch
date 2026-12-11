// bindgen の XML の読み取り（bindgen/xml.hpp）と、vk.xml の読み取り（bindgen/vk_registry.hpp）の
// テスト。libclang は要らない。
#include "bindgen/vk_registry.hpp"
#include "bindgen/xml.hpp"

#include <catch2/catch_test_macros.hpp>

#include <string>

using kirsch::bindgen::parse_vk_registry;
using kirsch::bindgen::VkCommand;

namespace xml = kirsch::bindgen::xml;

TEST_CASE("xml: 要素・属性・文字・実体参照", "[bindgen]") {
    const xml::ParseResult doc = xml::parse(R"(<?xml version='1.0' encoding='UTF-8'?>
<!-- comment -->
<root a="1" b='two &amp; &quot;three&quot;'>
    <item>x &lt; y</item><!-- inside -->
    <empty/>
    <item kind="k">const <type>T</type>* <name>p</name>[&#52;]</item>
</root>
)");
    REQUIRE(doc.root);
    CHECK(doc.error.empty());
    CHECK(doc.root->name == "root");
    CHECK(doc.root->attr("a") == "1");
    CHECK(doc.root->attr("b") == R"(two & "three")");
    CHECK(!doc.root->attr("c"));
    const auto items = doc.root->children_named("item");
    REQUIRE(items.size() == 2);
    CHECK(items.at(0)->text() == "x < y");
    CHECK(items.at(1)->attr("kind") == "k");
    CHECK(items.at(1)->text() == "const T* p[4]");
    REQUIRE(items.at(1)->child("name") != nullptr);
    CHECK(items.at(1)->child("name")->text() == "p");
    CHECK(doc.root->child("empty") != nullptr);
    CHECK(doc.root->child("none") == nullptr);
}

TEST_CASE("xml: 読めない文書は行を書いた誤り", "[bindgen]") {
    CHECK(!xml::parse("").root);
    const xml::ParseResult unclosed = xml::parse("<a>\n<b>\n</a>");
    CHECK(!unclosed.root);
    CHECK(unclosed.error.starts_with("line 3:"));
    CHECK(!xml::parse("<a x=1></a>").root);
    CHECK(!xml::parse("<a></a>trailing").root);
}

namespace {

constexpr const char* kRegistry = R"(<?xml version="1.0" encoding="UTF-8"?>
<registry>
    <types>
        <type category="struct" name="VkThingCreateInfo">
            <member values="VK_STRUCTURE_TYPE_THING_CREATE_INFO"><type>VkStructureType</type> <name>sType</name></member>
            <member optional="true">const <type>void</type>* <name>pNext</name></member>
        </type>
        <type category="struct" name="VkScOnly" api="vulkansc">
            <member values="VK_STRUCTURE_TYPE_SC"><type>VkStructureType</type> <name>sType</name></member>
        </type>
        <type category="struct" name="VkThingCreateInfoKHR" alias="VkThingCreateInfo"/>
    </types>
    <commands>
        <command>
            <proto><type>VkResult</type> <name>vkEnumerateThings</name></proto>
            <param><type>VkDevice</type> <name>device</name></param>
            <param optional="false,true"><type>uint32_t</type>* <name>pThingCount</name></param>
            <param optional="true" len="pThingCount"><type>VkThing</type>* <name>pThings</name></param>
        </command>
        <command>
            <proto><type>void</type> <name>vkUseNames</name></proto>
            <param><type>uint32_t</type> <name>nameCount</name></param>
            <param len="nameCount,null-terminated">const <type>char</type>* const* <name>ppNames</name></param>
            <param api="vulkansc"><type>uint32_t</type> <name>scOnly</name></param>
        </command>
        <command name="vkEnumerateThingsKHR" alias="vkEnumerateThings"/>
    </commands>
</registry>
)";

} // namespace

TEST_CASE("vk.xml: struct のメンバの決まった値", "[bindgen]") {
    const auto registry = parse_vk_registry(kRegistry);
    REQUIRE(registry);
    CHECK(registry->member_value("VkThingCreateInfo", "sType") ==
          "VK_STRUCTURE_TYPE_THING_CREATE_INFO");
    CHECK(registry->member_value("VkThingCreateInfo", "pNext").empty());
    CHECK(registry->member_value("VkNone", "sType").empty());
    // Vulkan SC だけのものは読まない
    CHECK(registry->member_value("VkScOnly", "sType").empty());
}

TEST_CASE("vk.xml: 関数の引数の optional と len", "[bindgen]") {
    const auto registry = parse_vk_registry(kRegistry);
    REQUIRE(registry);
    const VkCommand* enumerate = registry->command("vkEnumerateThings");
    REQUIRE(enumerate != nullptr);
    REQUIRE(enumerate->params.size() == 3);
    CHECK(enumerate->params.at(0).name == "device");
    CHECK(enumerate->params.at(0).pointers == 0);
    CHECK(!enumerate->params.at(1).optional); // "false,true" は最初の値
    CHECK(enumerate->params.at(1).pointers == 1);
    CHECK(enumerate->params.at(2).optional);
    CHECK(enumerate->params.at(2).len == "pThingCount");
    CHECK(!enumerate->params.at(2).is_const);

    const VkCommand* names = registry->command("vkUseNames");
    REQUIRE(names != nullptr);
    REQUIRE(names->params.size() == 2); // Vulkan SC だけの引数は除く
    CHECK(names->params.at(1).len == "nameCount");
    CHECK(names->params.at(1).pointers == 2);
    CHECK(names->params.at(1).is_const);

    // 別名の関数は元の関数の引数
    const VkCommand* alias = registry->command("vkEnumerateThingsKHR");
    REQUIRE(alias != nullptr);
    CHECK(alias->params.size() == 3);
    CHECK(registry->command("vkNone") == nullptr);
}

TEST_CASE("vk.xml: registry でない文書は誤り", "[bindgen]") {
    CHECK(!parse_vk_registry("<other/>"));
    CHECK(!parse_vk_registry("<registry>"));
}
