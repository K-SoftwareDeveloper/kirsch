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
    // git にオプションとして読まれる値（`--upload-pack=...` でコマンドを実行できてしまう）
    CHECK(codes(head + "x = { git = \"--upload-pack=touch /tmp/pwned\" }\n") == invalid);
    CHECK(codes(head + "x = { git = \"https://e.com/x\", rev = \"--output=/tmp/x\" }\n") ==
          invalid);
    CHECK(codes(head + "x = { git = \"https://e.com/x\", branch = \"a\\nb\" }\n") == invalid);
    // vcpkg・pkg-config の名前（パスや生成する CMake に入る）
    const std::string base = "[package]\nname = \"a\"\nversion = \"1\"\n";
    CHECK(codes(base + "[cpp.dependencies]\n\"../../scripts\" = \"*\"\n") == invalid);
    CHECK(codes(base + "[cpp.dependencies]\nFmt = \"*\"\n") == invalid);
    CHECK(codes(base + "[cpp.dependencies]\nfmt = \"1.0\\\" x\"\n") == invalid);
    CHECK(codes(base + "[cpp.dependencies]\nsdl3 = { features = [\"../x\"] }\n") == invalid);
    CHECK(codes(base + "[system.dependencies]\n\"a b\" = \"*\"\n") == invalid);
    CHECK(codes(base + "[system.dependencies]\nglfw3 = \"3.3 \\\"\"\n") == invalid);
    CHECK(codes(base + "[cpp.dependencies]\nnlohmann-json = \"3.11.3#1\"\n"
                       "[system.dependencies]\n\"gtk+-3.0\" = \"*\"\nglfw3 = \"3.3\"\n")
              .empty());
    // 位置の付いたメッセージ
    const Parsed p = parse("[package]\nname = \"a\"\nversion = \"1\"\nedition = 1\n");
    REQUIRE(p.messages.size() == 1);
    CHECK(p.messages.front() == "[package] に知らないキー `edition` がある");
}

TEST_CASE("kirsch.toml の lang", "[manifest][i18n]") {
    using kirsch::i18n::Language;
    const std::string base = "[package]\nname = \"a\"\nversion = \"1\"\n";
    CHECK_FALSE(parse(base).manifest->lang.has_value());
    CHECK(parse(base + "lang = \"en\"\n").manifest->lang == Language::English);
    CHECK(parse(base + "lang = \"ja\"\n").manifest->lang == Language::Japanese);
    CHECK(parse(base + "lang = \"fr\"\n").codes == std::vector<Code>{Code::InvalidManifest});
    CHECK(parse(base + "lang = 1\n").codes == std::vector<Code>{Code::InvalidManifest});

    // 読む前に lang だけを読む（誤りがあっても報告しない）
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "kirsch-manifest-lang-test";
    fs::create_directories(dir);
    const auto lang_of = [&](const std::string& text) {
        std::ofstream{dir / "kirsch.toml"} << text;
        return kirsch::driver::read_manifest_language(dir / "kirsch.toml");
    };
    CHECK(lang_of(base + "lang = \"ja\"\n") == Language::Japanese);
    CHECK(lang_of(base + "lang = \"en\"\nedition = 1\n") == Language::English);
    CHECK_FALSE(lang_of(base).has_value());
    CHECK_FALSE(lang_of(base + "lang = \"fr\"\n").has_value());
    CHECK_FALSE(lang_of("[package\n").has_value());
    fs::remove_all(dir);
    CHECK_FALSE(kirsch::driver::read_manifest_language(dir / "kirsch.toml").has_value());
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
