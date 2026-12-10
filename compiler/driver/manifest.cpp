#include "driver/manifest.hpp"

#include "i18n/i18n.hpp"
#include "lexer/token.hpp"

#include <toml++/toml.hpp>

#include <algorithm>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <utility>

namespace kirsch::driver {

namespace {

bool is_lower_alnum(char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
}

// vcpkg のポート・機能の名前（英小文字・数字を `-` でつないだもの）なら true。
bool is_vcpkg_name(std::string_view name) {
    if (name.empty() || name.front() == '-' || name.back() == '-' ||
        name.find("--") != std::string_view::npos) {
        return false;
    }
    return std::ranges::all_of(name, [](char c) { return is_lower_alnum(c) || c == '-'; });
}

// pkg-config のパッケージの名前なら true。
bool is_pkg_config_name(std::string_view name) {
    if (name.empty() || name.front() == '-' || name.front() == '.') {
        return false;
    }
    return std::ranges::all_of(name, [](char c) {
        return is_lower_alnum(c) || (c >= 'A' && c <= 'Z') || c == '.' || c == '_' || c == '+' ||
               c == '-';
    });
}

// 版の書き方（空・`*`・英数字と `.` `_` `+` `~` `-` `#`）なら true。生成する CMake・JSON に
// 入れるので、引用符や空白、制御文字を通さない。
bool is_version_text(std::string_view version) {
    if (version.empty() || version == "*") {
        return true;
    }
    if (version.front() == '-') {
        return false;
    }
    return std::ranges::all_of(version, [](char c) {
        return is_lower_alnum(c) || (c >= 'A' && c <= 'Z') || c == '.' || c == '_' || c == '+' ||
               c == '~' || c == '-' || c == '#';
    });
}

using diag::Code;
using diag::Diagnostic;

class ManifestReader {
public:
    ManifestReader(const source::SourceFile& file, diag::DiagnosticEngine& diagnostics)
        : file_(file), diagnostics_(diagnostics) {}

    std::optional<Manifest> read() {
        toml::table root;
        // toml++ は構文の誤りを例外で知らせる。kirsch のコードは例外を使わない方針
        // (docs/tech-stack.md §2.1) なので、toml++ との境界であるここでだけ受け止める
        try {
            root = toml::parse(file_.text(), std::string_view{file_.path()});
        } catch (const toml::parse_error& e) {
            report(Diagnostic::error(
                       Code::InvalidManifest,
                       i18n::format("kirsch.toml の構文が正しくない: {}", e.description()))
                       .primary(span_of(e.source())));
            return std::nullopt;
        }
        Manifest manifest;
        known_keys(root, {"package", "dependencies", "cpp", "system", "build"}, "kirsch.toml");
        read_package(root, manifest);
        read_dependencies(root, manifest);
        read_cpp_dependencies(root, manifest);
        read_system_dependencies(root, manifest);
        read_build(root, manifest);
        if (failed_) {
            return std::nullopt;
        }
        return manifest;
    }

private:
    // ManifestReader は parse_manifest() の間だけ使う短命なオブジェクト
    // NOLINTBEGIN(cppcoreguidelines-avoid-const-or-ref-data-members)
    const source::SourceFile& file_;
    diag::DiagnosticEngine& diagnostics_;
    // NOLINTEND(cppcoreguidelines-avoid-const-or-ref-data-members)
    bool failed_ = false;

    void report(Diagnostic d) {
        failed_ = true;
        diagnostics_.report(std::move(d));
    }

    void error(const toml::node* node, std::string message, std::optional<std::string> help = {}) {
        auto d = Diagnostic::error(Code::InvalidManifest, std::move(message));
        if (node != nullptr) {
            d.primary(span_of(node->source()));
        } else {
            d.primary(source::Span{.file = file_.id(), .begin = 0, .end = 0});
        }
        if (help) {
            d.help(*help);
        }
        report(std::move(d));
    }

    // toml++ の位置（1 から数える行・列）をソースの範囲に直す。
    std::uint32_t offset_of(const toml::source_position& pos) const {
        if (pos.line == 0 || pos.line > file_.line_count()) {
            return file_.size();
        }
        const std::uint32_t start = file_.line_start(pos.line);
        const auto line_size = static_cast<std::uint32_t>(file_.line_text(pos.line).size());
        const std::uint32_t column = pos.column == 0 ? 0 : pos.column - 1;
        return start + std::min(column, line_size);
    }

    source::Span span_of(const toml::source_region& region) const {
        const std::uint32_t begin = offset_of(region.begin);
        const std::uint32_t end = std::max(begin, offset_of(region.end));
        return {.file = file_.id(), .begin = begin, .end = end};
    }

    void known_keys(const toml::table& table, std::initializer_list<std::string_view> keys,
                    std::string_view where) {
        for (const auto& [key, node] : table) {
            if (std::ranges::find(keys, key.str()) == keys.end()) {
                auto d = Diagnostic::error(
                    Code::InvalidManifest,
                    i18n::format("{} に知らないキー `{}` がある", where, key.str()));
                d.primary(span_of(key.source()));
                std::string list;
                for (const std::string_view k : keys) {
                    list += list.empty() ? "" : ", ";
                    list += std::format("`{}`", k);
                }
                d.note(i18n::format("書けるキー: {}", list));
                report(std::move(d));
            }
        }
    }

    // table の key の文字列。なければ nullopt（required なら報告する）。
    std::optional<std::string> string_value(const toml::table& table, std::string_view key,
                                            std::string_view where, bool required,
                                            const toml::node* owner) {
        const toml::node* node = table.get(key);
        if (node == nullptr) {
            if (required) {
                error(owner, i18n::format("{} に `{}` がない", where, key),
                      i18n::format("`{} = \"...\"` と書く", key));
            }
            return std::nullopt;
        }
        if (const auto* s = node->as_string()) {
            return s->get();
        }
        error(node, i18n::format("{} の `{}` は文字列で書く", where, key));
        return std::nullopt;
    }

    const toml::table* table_value(const toml::table& root, std::string_view key,
                                   std::string_view where) {
        const toml::node* node = root.get(key);
        if (node == nullptr) {
            return nullptr;
        }
        if (const auto* table = node->as_table()) {
            return table;
        }
        error(node, i18n::format("`{}` は表（`[{}]`）で書く", where, where));
        return nullptr;
    }

    void read_package(const toml::table& root, Manifest& manifest) {
        const toml::table* package = table_value(root, "package", "package");
        if (package == nullptr) {
            if (root.get("package") == nullptr) {
                error(nullptr, i18n::tr("kirsch.toml に [package] がない"),
                      i18n::tr("`[package]` に `name = \"...\"` と `version = \"...\"` を書く"));
            }
            return;
        }
        known_keys(*package, {"name", "version", "lang"}, "[package]");
        if (auto name = string_value(*package, "name", "[package]", true, package)) {
            if (!is_valid_package_name(*name)) {
                error(package->get("name"), i18n::format("パッケージの名前 `{}` は使えない", *name),
                      i18n::tr("英小文字・数字・`_` だけで書き、英小文字で始める（予約語と `std` "
                               "は使えない）"));
            }
            manifest.name = std::move(*name);
        }
        if (auto version = string_value(*package, "version", "[package]", true, package)) {
            manifest.version = std::move(*version);
        }
        if (auto lang = string_value(*package, "lang", "[package]", false, package)) {
            manifest.lang = i18n::parse_language(*lang);
            if (!manifest.lang) {
                error(package->get("lang"), i18n::format("メッセージの言語 `{}` は使えない", *lang),
                      i18n::tr("`lang = \"en\"`（英語）か `lang = \"ja\"`（日本語）と書く"));
            }
        }
    }

    void read_dependencies(const toml::table& root, Manifest& manifest) {
        const toml::table* deps = table_value(root, "dependencies", "dependencies");
        if (deps == nullptr) {
            return;
        }
        for (const auto& [key, node] : *deps) {
            Dependency dep;
            dep.name = std::string{key.str()};
            dep.span = span_of(key.source());
            if (!is_valid_package_name(dep.name)) {
                error(&node, i18n::format("依存パッケージの名前 `{}` は使えない", dep.name),
                      i18n::tr("英小文字・数字・`_` だけで書き、英小文字で始める（予約語と `std` "
                               "は使えない）"));
                continue;
            }
            if (const auto* version = node.as_string()) {
                dep.version = version->get();
                manifest.dependencies.push_back(std::move(dep));
                continue;
            }
            const auto* table = node.as_table();
            if (table == nullptr) {
                error(&node, i18n::format("依存パッケージ `{}` は文字列か表で書く", dep.name),
                      i18n::tr(
                          "`name = { git = \"https://...\" }` か `name = { path = \"../name\" }`"));
                continue;
            }
            const std::string where = i18n::format("依存パッケージ `{}`", dep.name);
            known_keys(*table, {"git", "rev", "tag", "branch", "path", "version"}, where);
            dep.git = string_value(*table, "git", where, false, table).value_or("");
            dep.rev = string_value(*table, "rev", where, false, table).value_or("");
            dep.tag = string_value(*table, "tag", where, false, table).value_or("");
            dep.branch = string_value(*table, "branch", where, false, table).value_or("");
            dep.path = string_value(*table, "path", where, false, table).value_or("");
            dep.version = string_value(*table, "version", where, false, table).value_or("");
            const int picks = static_cast<int>(!dep.rev.empty()) +
                              static_cast<int>(!dep.tag.empty()) +
                              static_cast<int>(!dep.branch.empty());
            if (dep.git.empty() && dep.path.empty() && dep.version.empty()) {
                error(table, i18n::format("{} の取得元がない", where),
                      i18n::tr("`git = \"https://...\"` か `path = \"...\"` を書く"));
            } else if (!dep.git.empty() && !dep.path.empty()) {
                error(table, i18n::format("{} に `git` と `path` を両方は書けない", where));
            } else if (picks > 1) {
                error(table, i18n::format("{} の `rev` / `tag` / `branch` は 1 つだけ書く", where));
            } else if (picks > 0 && dep.git.empty()) {
                error(table,
                      i18n::format("{} の `rev` / `tag` / `branch` は `git` と一緒に書く", where));
            }
            for (const auto& [key_name, value] :
                 {std::pair<std::string_view, const std::string&>{"git", dep.git},
                  {"rev", dep.rev},
                  {"tag", dep.tag},
                  {"branch", dep.branch}}) {
                if (!value.empty() && !is_safe_git_argument(value)) {
                    error(table->get(key_name),
                          i18n::format("{} の `{}` は使えない", where, key_name),
                          i18n::tr("`-` で始まる値と、改行などの制御文字を含む値は使えない"));
                }
            }
            manifest.dependencies.push_back(std::move(dep));
        }
    }

    void read_cpp_dependencies(const toml::table& root, Manifest& manifest) {
        const toml::table* cpp = table_value(root, "cpp", "cpp");
        if (cpp == nullptr) {
            return;
        }
        known_keys(*cpp, {"dependencies"}, "[cpp]");
        const toml::table* deps = table_value(*cpp, "dependencies", "cpp.dependencies");
        if (deps == nullptr) {
            return;
        }
        for (const auto& [key, node] : *deps) {
            CppDependency dep{.name = std::string{key.str()}, .version = {}, .features = {}};
            if (const auto* version = node.as_string()) {
                dep.version = version->get();
            } else if (const auto* table = node.as_table()) {
                const std::string where = i18n::format("C++ の依存ライブラリ `{}`", dep.name);
                known_keys(*table, {"version", "features"}, where);
                dep.version = string_value(*table, "version", where, false, table).value_or("");
                if (const toml::node* features = table->get("features")) {
                    const auto* array = features->as_array();
                    if (array == nullptr) {
                        error(features,
                              i18n::format("{} の `features` は文字列の配列で書く", where));
                    } else {
                        for (const toml::node& f : *array) {
                            if (const auto* s = f.as_string()) {
                                dep.features.push_back(s->get());
                            } else {
                                error(&f,
                                      i18n::format("{} の `features` は文字列の配列で書く", where));
                            }
                        }
                    }
                }
            } else {
                error(&node,
                      i18n::format("C++ の依存ライブラリ `{}` は文字列か表で書く", dep.name));
                continue;
            }
            // 名前は vcpkg のポートのディレクトリ（ports/<名前>）とライブラリの置き場所
            // （share/<名前>）に使うので、`..` や `/` を含む名前を通さない
            if (!is_vcpkg_name(dep.name)) {
                error(&node, i18n::format("C++ の依存ライブラリの名前 `{}` は使えない", dep.name),
                      i18n::tr("vcpkg の名前（英小文字・数字を `-` でつないだもの。例: `fmt`、"
                               "`nlohmann-json`）で書く"));
                continue;
            }
            if (std::ranges::any_of(dep.features,
                                    [](const std::string& f) { return !is_vcpkg_name(f); })) {
                error(&node,
                      i18n::format("C++ の依存ライブラリ `{}` の `features` に使えない名前が"
                                   "ある",
                                   dep.name),
                      i18n::tr("英小文字・数字を `-` でつないだ名前で書く"));
                continue;
            }
            if (!is_version_text(dep.version)) {
                error(&node,
                      i18n::format("C++ の依存ライブラリ `{}` の版 `{}` は使えない", dep.name,
                                   dep.version),
                      i18n::tr("vcpkg の版の名前（例: `12.2.1`）か `\"*\"` で書く"));
                continue;
            }
            manifest.cpp_dependencies.push_back(std::move(dep));
        }
    }

    void read_system_dependencies(const toml::table& root, Manifest& manifest) {
        const toml::table* system = table_value(root, "system", "system");
        if (system == nullptr) {
            return;
        }
        known_keys(*system, {"dependencies"}, "[system]");
        const toml::table* deps = table_value(*system, "dependencies", "system.dependencies");
        if (deps == nullptr) {
            return;
        }
        for (const auto& [key, node] : *deps) {
            const auto* version = node.as_string();
            if (version == nullptr) {
                error(&node, i18n::format("OS のライブラリ `{}` は版の文字列で書く（\"*\" なら版を"
                                          "問わない）",
                                          key.str()));
                continue;
            }
            if (!is_pkg_config_name(key.str())) {
                error(&node, i18n::format("OS のライブラリの名前 `{}` は使えない", key.str()),
                      i18n::tr("pkg-config の名前（英数字と `.` `_` `+` `-`。例: `glfw3`）で書く"));
                continue;
            }
            if (!is_version_text(version->get())) {
                error(&node,
                      i18n::format("OS のライブラリ `{}` の版 `{}` は使えない", key.str(),
                                   version->get()),
                      i18n::tr("版の数字（例: `3.3`）か `\"*\"` で書く"));
                continue;
            }
            manifest.system_dependencies.push_back(
                {.name = std::string{key.str()}, .version = version->get()});
        }
    }

    void read_build(const toml::table& root, Manifest& manifest) {
        const toml::table* build = table_value(root, "build", "build");
        if (build == nullptr) {
            return;
        }
        known_keys(*build, {"cpp-compiler"}, "[build]");
        if (auto compiler = string_value(*build, "cpp-compiler", "[build]", false, build)) {
            manifest.cpp_compiler = compiler->empty() ? "auto" : std::move(*compiler);
        }
    }
};

} // namespace

bool is_git_commit(std::string_view text) {
    constexpr std::size_t kSha1Length = 40;
    constexpr std::size_t kSha256Length = 64;
    if (text.size() != kSha1Length && text.size() != kSha256Length) {
        return false;
    }
    return std::ranges::all_of(
        text, [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

bool is_safe_git_argument(std::string_view text) {
    if (text.empty() || text.front() == '-') {
        return false;
    }
    return std::ranges::none_of(text, [](char c) {
        const auto byte = static_cast<unsigned char>(c);
        return byte < 0x20 || byte == 0x7f;
    });
}

bool is_valid_package_name(std::string_view name) {
    if (name.empty() || name.front() < 'a' || name.front() > 'z') {
        return false;
    }
    const bool chars_ok = std::ranges::all_of(
        name, [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; });
    // `std` は標準ライブラリ（`import std.math;`）と区別できなくなるので使えない
    return chars_ok && name != "std" && !lexer::keyword_kind(name).has_value();
}

std::optional<Manifest> load_manifest(const std::filesystem::path& path,
                                      source::SourceManager& sources,
                                      diag::DiagnosticEngine& diagnostics) {
    const auto id = sources.load_file(path.string());
    if (!id) {
        diagnostics.report(diag::load_error_diagnostic(id.error()));
        return std::nullopt;
    }
    return parse_manifest(sources.file(*id), diagnostics);
}

std::optional<i18n::Language> read_manifest_language(const std::filesystem::path& path) {
    toml::table root;
    try {
        root = toml::parse_file(path.string());
    } catch (const toml::parse_error&) {
        return std::nullopt;
    }
    const std::optional<std::string> lang = root["package"]["lang"].value<std::string>();
    return lang ? i18n::parse_language(*lang) : std::nullopt;
}

void use_project_language(const std::optional<std::filesystem::path>& project_root) {
    i18n::choose_language(project_root ? read_manifest_language(*project_root / "kirsch.toml")
                                       : std::nullopt);
}

std::optional<std::filesystem::path> find_project_root(const std::filesystem::path& start) {
    std::error_code ec;
    std::filesystem::path dir = std::filesystem::absolute(start, ec);
    if (ec) {
        return std::nullopt;
    }
    while (true) {
        if (std::filesystem::is_regular_file(dir / "kirsch.toml", ec)) {
            return dir;
        }
        if (!dir.has_parent_path() || dir.parent_path() == dir) {
            return std::nullopt;
        }
        dir = dir.parent_path();
    }
}

std::optional<Manifest> parse_manifest(const source::SourceFile& file,
                                       diag::DiagnosticEngine& diagnostics) {
    return ManifestReader{file, diagnostics}.read();
}

} // namespace kirsch::driver
