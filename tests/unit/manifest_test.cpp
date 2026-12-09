// kirsch.toml の読み込み（driver/manifest.hpp）のテスト。
#include "diag/diagnostic.hpp"
#include "driver/manifest.hpp"
#include "source/source_manager.hpp"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

using kirsch::diag::Code;
using kirsch::diag::DiagnosticEngine;
using kirsch::driver::Manifest;
using kirsch::driver::parse_manifest;
using kirsch::source::SourceManager;

namespace {

struct Parsed {
    std::optional<Manifest> manifest;
    std::vector<Code> codes;
    std::vector<std::string> messages;
};

Parsed parse(const std::string& text) {
    SourceManager sources;
    DiagnosticEngine diagnostics;
    const auto id = sources.add_file("kirsch.toml", text);
    REQUIRE(id.has_value());
    Parsed result{
        .manifest = parse_manifest(sources.file(*id), diagnostics), .codes = {}, .messages = {}};
    for (const auto& d : diagnostics.diagnostics()) {
        result.codes.push_back(d.code);
        result.messages.push_back(d.message);
    }
    return result;
}

} // namespace

TEST_CASE("kirsch.toml を読む", "[manifest]") {
    const Parsed p = parse(R"(
[package]
name = "myapp"
version = "0.1.0"

[dependencies]
json = "1.2"
mathlib = { git = "https://example.com/mathlib", tag = "v1.0" }
util = { path = "../util" }

[cpp.dependencies]
fmt = "11.0"
sdl3 = { version = "3.2", features = ["vulkan"] }

[build]
cpp-compiler = "g++"
)");
    REQUIRE(p.manifest.has_value());
    const Manifest& m = *p.manifest;
    CHECK(m.name == "myapp");
    CHECK(m.version == "0.1.0");
    REQUIRE(m.dependencies.size() == 3);
    CHECK(m.dependencies.at(0).name == "json");
    CHECK(m.dependencies.at(0).version == "1.2");
    CHECK(m.dependencies.at(1).git == "https://example.com/mathlib");
    CHECK(m.dependencies.at(1).tag == "v1.0");
    CHECK(m.dependencies.at(2).path == "../util");
    REQUIRE(m.cpp_dependencies.size() == 2);
    CHECK(m.cpp_dependencies.at(1).features == std::vector<std::string>{"vulkan"});
    CHECK(m.cpp_compiler == "g++");
}

TEST_CASE("kirsch.toml の最小の形", "[manifest]") {
    const Parsed p = parse("[package]\nname = \"a\"\nversion = \"1.0.0\"\n");
    REQUIRE(p.manifest.has_value());
    CHECK(p.manifest->dependencies.empty());
    CHECK(p.manifest->cpp_compiler == "auto");
}

TEST_CASE("kirsch.toml の誤り", "[manifest]") {
    const auto codes = [](const std::string& text) { return parse(text).codes; };
    const std::vector<Code> invalid{Code::InvalidManifest};
    CHECK(codes("[package\n") == invalid);                             // 構文
    CHECK(codes("") == invalid);                                       // [package] がない
    CHECK(codes("[package]\nversion = \"1\"\n") == invalid);           // name がない
    CHECK(codes("[package]\nname = 1\nversion = \"1\"\n") == invalid); // 型
    CHECK(codes("[package]\nname = \"My-App\"\nversion = \"1\"\n") == invalid);
    CHECK(codes("[package]\nname = \"struct\"\nversion = \"1\"\n") == invalid); // 予約語
    CHECK(codes("[package]\nname = \"std\"\nversion = \"1\"\n") == invalid);    // 標準ライブラリ
    CHECK(codes("[package]\nname = \"a\"\nversion = \"1\"\nedition = 1\n") == invalid);
    CHECK(codes("[package]\nname = \"a\"\nversion = \"1\"\n[deps]\n") == invalid);
    const std::string head = "[package]\nname = \"a\"\nversion = \"1\"\n[dependencies]\n";
    CHECK(codes(head + "x = {}\n") == invalid);
    CHECK(codes(head + "x = { git = \"g\", path = \"p\" }\n") == invalid);
    CHECK(codes(head + "x = { git = \"g\", tag = \"t\", rev = \"r\" }\n") == invalid);
    CHECK(codes(head + "x = { path = \"p\", tag = \"t\" }\n") == invalid);
    CHECK(codes(head + "x = 3\n") == invalid);
    // 位置の付いたメッセージ
    const Parsed p = parse("[package]\nname = \"a\"\nversion = \"1\"\nedition = 1\n");
    REQUIRE(p.messages.size() == 1);
    CHECK(p.messages.front() == "[package] に知らないキー `edition` がある");
}

TEST_CASE("プロジェクトのルートを探す", "[manifest]") {
    namespace fs = std::filesystem;
    const fs::path root = fs::temp_directory_path() / "kirsch-manifest-test";
    fs::remove_all(root);
    fs::create_directories(root / "src" / "geometry");
    {
        std::ofstream{root / "kirsch.toml"} << "[package]\nname = \"a\"\nversion = \"1\"\n";
    }
    CHECK(kirsch::driver::find_project_root(root / "src" / "geometry") == root);
    CHECK(kirsch::driver::find_project_root(root) == root);
    fs::remove(root / "kirsch.toml");
    CHECK_FALSE(kirsch::driver::find_project_root(root / "src").has_value());
    fs::remove_all(root);
}
