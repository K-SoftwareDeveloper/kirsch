// 依存するパッケージ（driver/deps.hpp）と、パッケージをまたぐ import（driver/compile.hpp）の
// テスト。git の依存は tests/cli/deps.cmake で確かめる。
#include "diag/diagnostic.hpp"
#include "driver/compile.hpp"
#include "driver/deps.hpp"
#include "driver/manifest.hpp"
#include "driver/vcpkg.hpp"
#include "source/source_manager.hpp"

#include <catch2/catch_test_macros.hpp>
#include <unistd.h>

#include <atomic>
#include <filesystem>
#include <format>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using kirsch::diag::Code;
using kirsch::diag::DiagnosticEngine;
using kirsch::driver::Lockfile;
using kirsch::driver::Package;
using kirsch::source::SourceManager;

namespace {

// テストごとの一時ディレクトリ。破棄するときに消す。
class TempDir {
public:
    TempDir() {
        static std::atomic<int> counter{0};
        path_ = std::filesystem::temp_directory_path() /
                ("kirsch-deps-test-" + std::to_string(::getpid()) + "-" +
                 std::to_string(counter.fetch_add(1)));
        std::filesystem::remove_all(path_);
        std::filesystem::create_directories(path_);
    }

    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;
    TempDir(TempDir&&) = delete;
    TempDir& operator=(TempDir&&) = delete;

    ~TempDir() {
        std::error_code ec;
        std::filesystem::remove_all(path_, ec);
    }

    [[nodiscard]] const std::filesystem::path& path() const { return path_; }

    // path からの相対パス file に text を書く。
    void write(const std::filesystem::path& file, std::string_view text) const {
        const std::filesystem::path full = path_ / file;
        std::filesystem::create_directories(full.parent_path());
        std::ofstream{full, std::ios::binary} << text;
    }

private:
    std::filesystem::path path_;
};

std::string manifest(std::string_view name, std::string_view deps = "") {
    return std::format("[package]\nname = \"{}\"\nversion = \"0.1.0\"\n\n[dependencies]\n{}", name,
                       deps);
}

struct Resolved {
    std::optional<std::vector<Package>> packages;
    std::vector<Code> codes;
};

Resolved resolve(const std::filesystem::path& root) {
    SourceManager sources;
    DiagnosticEngine diagnostics;
    const auto m = kirsch::driver::load_manifest(root / "kirsch.toml", sources, diagnostics);
    REQUIRE(m);
    Resolved result;
    result.packages = kirsch::driver::resolve_packages(root, *m, sources, diagnostics);
    for (const auto& d : diagnostics.diagnostics()) {
        result.codes.push_back(d.code);
    }
    return result;
}

} // namespace

TEST_CASE("deps: kirsch.lock round-trips", "[deps]") {
    Lockfile lock;
    lock.packages.push_back({
        .name = "mathlib",
        .git = "https://example.com/a \"b\".git",
        .rev = {},
        .tag = "v1.0",
        .branch = {},
        .commit = "0123456789abcdef0123456789abcdef01234567",
    });
    lock.packages.push_back({
        .name = "util",
        .git = "https://example.com/util",
        .rev = {},
        .tag = {},
        .branch = "main",
        .commit = "fedcba9876543210fedcba9876543210fedcba98",
    });
    const std::string text = kirsch::driver::format_lockfile(lock);
    CHECK(text.contains("version = 1\n"));
    CHECK(text.contains("tag = \"v1.0\"\n"));
    CHECK(text.contains(R"(git = "https://example.com/a \"b\".git")"));

    SourceManager sources;
    DiagnosticEngine diagnostics;
    const auto id = sources.add_file("kirsch.lock", text);
    REQUIRE(id);
    const auto parsed = kirsch::driver::parse_lockfile(sources.file(*id), diagnostics);
    REQUIRE(parsed);
    REQUIRE(parsed->packages.size() == 2);
    CHECK(parsed->packages.at(0).git == lock.packages.at(0).git);
    CHECK(parsed->packages.at(0).tag == "v1.0");
    CHECK(parsed->packages.at(1).branch == "main");
    CHECK(parsed->packages.at(1).commit == lock.packages.at(1).commit);
    CHECK(kirsch::driver::format_lockfile(*parsed) == text);
}

TEST_CASE("deps: kirsch.lock keeps the vcpkg baseline", "[deps]") {
    Lockfile lock;
    lock.vcpkg_baseline = "1d9c66f58d1222d00311679bc5e7c1ebaa44ed35";
    const std::string text = kirsch::driver::format_lockfile(lock);
    CHECK(text.contains("[cpp]\nvcpkg-baseline = \"1d9c66f58d1222d00311679bc5e7c1ebaa44ed35\"\n"));
    SourceManager sources;
    DiagnosticEngine diagnostics;
    const auto id = sources.add_file("kirsch.lock", text);
    REQUIRE(id);
    const auto parsed = kirsch::driver::parse_lockfile(sources.file(*id), diagnostics);
    REQUIRE(parsed);
    CHECK(parsed->vcpkg_baseline == lock.vcpkg_baseline);
    CHECK(parsed->packages.empty());

    // ファイルに書いて読む（kirsch.lock がなければ作る）
    const TempDir dir;
    CHECK(kirsch::driver::locked_vcpkg_baseline(dir.path()).value_or("x").empty());
    const std::string baseline = "abcdef0123456789abcdef0123456789abcdef01";
    REQUIRE(kirsch::driver::lock_vcpkg_baseline(dir.path(), baseline));
    CHECK(kirsch::driver::locked_vcpkg_baseline(dir.path()).value_or("") == baseline);
}

TEST_CASE("deps: vcpkg.json for [cpp.dependencies]", "[deps]") {
    const std::vector<kirsch::driver::CppDependency> deps{
        {.name = "fmt", .version = "12.2.1", .features = {}},
        {.name = "zlib", .version = "*", .features = {}},
        {.name = "sdl3", .version = {}, .features = {"vulkan", "x11"}},
    };
    CHECK(kirsch::driver::vcpkg_manifest_json(deps, "abc") ==
          "{\n"
          "  \"dependencies\": [\n"
          "    { \"name\": \"fmt\", \"version>=\": \"12.2.1\" },\n"
          "    \"zlib\",\n"
          "    { \"name\": \"sdl3\", \"features\": [\"vulkan\", \"x11\"] }\n"
          "  ],\n"
          "  \"builtin-baseline\": \"abc\"\n"
          "}\n");
}

TEST_CASE("deps: broken kirsch.lock is E0017", "[deps]") {
    for (const char* text : {
             "version = 2\n",
             "version = 1\npackage = 3\n",
             "version = 1\n[[package]]\nname = \"x\"\n",
             "version = 1\n[cpp]\nvcpkg-baseline = 3\n",
             "= broken",
             // git にオプションとして渡されうるコミット（kirsch.lock
             // も他人が書いたものかもしれない）
             "version = 1\n[[package]]\nname = \"x\"\ngit = \"https://e.com/x\"\n"
             "commit = \"--upload-pack=touch /tmp/pwned\"\n",
             "version = 1\n[cpp]\nvcpkg-baseline = \"--output=/tmp/x\"\n",
         }) {
        SourceManager sources;
        DiagnosticEngine diagnostics;
        const auto id = sources.add_file("kirsch.lock", text);
        REQUIRE(id);
        INFO(text);
        CHECK_FALSE(kirsch::driver::parse_lockfile(sources.file(*id), diagnostics));
        REQUIRE(diagnostics.diagnostics().size() == 1);
        CHECK(diagnostics.diagnostics().front().code == Code::DependencyFailed);
    }
}

TEST_CASE("deps: path dependencies and their dependencies", "[deps]") {
    const TempDir dir;
    dir.write(
        "app/kirsch.toml",
        manifest("app", "mathlib = { path = \"../mathlib\" }\nutil = { path = \"../util\" }\n"));
    dir.write("mathlib/kirsch.toml", manifest("mathlib", "util = { path = \"../util\" }\n"));
    dir.write("util/kirsch.toml", manifest("util"));
    const Resolved r = resolve(dir.path() / "app");
    CHECK(r.codes.empty());
    REQUIRE(r.packages);
    REQUIRE(r.packages->size() == 3);
    CHECK(r.packages->at(0).name == "app");
    CHECK(r.packages->at(1).name == "mathlib");
    CHECK(r.packages->at(2).name == "util");
    CHECK(r.packages->at(0).dependencies.at("mathlib") == 1);
    CHECK(r.packages->at(0).dependencies.at("util") == 2);
    CHECK(r.packages->at(1).dependencies.at("util") == 2);
    // git の依存がなければ kirsch.lock を作らない
    CHECK_FALSE(std::filesystem::exists(dir.path() / "app" / "kirsch.lock"));
}

TEST_CASE("deps: dependency errors", "[deps]") {
    SECTION("バージョンだけの指定") {
        const TempDir dir;
        dir.write("kirsch.toml", manifest("app", "json = \"1.2\"\n"));
        const Resolved r = resolve(dir.path());
        CHECK_FALSE(r.packages);
        CHECK(r.codes == std::vector<Code>{Code::DependencyFailed});
    }
    SECTION("ディレクトリがない") {
        const TempDir dir;
        dir.write("kirsch.toml", manifest("app", "lib = { path = \"missing\" }\n"));
        const Resolved r = resolve(dir.path());
        CHECK_FALSE(r.packages);
        CHECK(r.codes == std::vector<Code>{Code::DependencyFailed});
    }
    SECTION("パッケージの名前が違う") {
        const TempDir dir;
        dir.write("app/kirsch.toml", manifest("app", "lib = { path = \"../lib\" }\n"));
        dir.write("lib/kirsch.toml", manifest("other"));
        const Resolved r = resolve(dir.path() / "app");
        CHECK_FALSE(r.packages);
        CHECK(r.codes == std::vector<Code>{Code::DependencyFailed});
    }
    SECTION("同じ名前のパッケージを 2 つの取得元から") {
        const TempDir dir;
        dir.write("app/kirsch.toml", manifest("app", "a = { path = \"../a\" }\n"
                                                     "util = { path = \"../util\" }\n"));
        dir.write("a/kirsch.toml", manifest("a", "util = { path = \"vendor/util\" }\n"));
        dir.write("a/vendor/util/kirsch.toml", manifest("util"));
        dir.write("util/kirsch.toml", manifest("util"));
        const Resolved r = resolve(dir.path() / "app");
        CHECK_FALSE(r.packages);
        CHECK(r.codes == std::vector<Code>{Code::DependencyFailed});
    }
}

TEST_CASE("deps: import across packages", "[deps]") {
    const TempDir dir;
    dir.write("app/src/main.kirsch", R"(
import mathlib;
import mathlib.geo.point;
import shapes;
void main() {
    println(mathlib.norm2(point.Point{3, 4}));
    println(shapes.area());
}
)");
    // 依存するパッケージの中の import は、そのパッケージのモジュールと依存を指す
    dir.write("mathlib/src/lib.kirsch", R"(
import geo.point;
public int norm2(point.Point p) => p.x * p.x + p.y * p.y;
)");
    dir.write("mathlib/src/geo/point.kirsch", "public struct Point { int x; int y; }\n");
    // 入口のパッケージのモジュール（依存と同じ名前でなければ、そのまま使える）
    dir.write("app/src/shapes.kirsch", "public int area() => 6;\n");
    const std::vector<Package> packages{
        {.name = "app", .src_dir = dir.path() / "app" / "src", .dependencies = {{"mathlib", 1}}},
        {.name = "mathlib", .src_dir = dir.path() / "mathlib" / "src", .dependencies = {}},
    };
    SourceManager sources;
    DiagnosticEngine diagnostics;
    const auto files = kirsch::driver::compile_program_files(
        packages, dir.path() / "app" / "src" / "main.kirsch", sources, diagnostics);
    for (const auto& d : diagnostics.diagnostics()) {
        UNSCOPED_INFO(d.message);
    }
    REQUIRE(files);
    std::vector<std::string> paths;
    for (const auto& f : *files) {
        paths.push_back(f.path);
    }
    CHECK(paths == std::vector<std::string>{"main.hpp", "main.cpp", "mathlib.hpp", "mathlib.cpp",
                                            "mathlib/geo/point.hpp", "mathlib/geo/point.cpp",
                                            "shapes.hpp", "shapes.cpp"});

    SECTION("依存にないモジュール") {
        dir.write("app/src/main.kirsch", "import mathlib.missing;\nvoid main() {}\n");
        SourceManager s2;
        DiagnosticEngine d2;
        CHECK_FALSE(kirsch::driver::compile_program_files(
            packages, dir.path() / "app" / "src" / "main.kirsch", s2, d2));
        REQUIRE(d2.diagnostics().size() == 1);
        CHECK(d2.diagnostics().front().code == Code::ModuleNotFound);
        REQUIRE_FALSE(d2.diagnostics().front().children.empty());
        // パスの区切りは OS のもの（Windows では \）
        const std::string missing =
            std::filesystem::path{"mathlib/src/missing.kirsch"}.make_preferred().string();
        CHECK(d2.diagnostics().front().children.front().text.contains(missing));
    }
}
