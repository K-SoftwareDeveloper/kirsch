#include "driver/add.hpp"

#include "driver/deps.hpp"
#include "driver/manifest.hpp"
#include "driver/vcpkg.hpp"
#include "i18n/i18n.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace kirsch::driver {

namespace {

using diag::Code;
using diag::Diagnostic;

// TOML の基本文字列 `"..."`。
std::string toml_string(std::string_view text) {
    std::string out = "\"";
    for (const char c : text) {
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (c == '\n') {
            out += "\\n";
        } else if (c == '\t') {
            out += "\\t";
        } else {
            out += c;
        }
    }
    out += '"';
    return out;
}

std::string_view trim(std::string_view text) {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) {
        text.remove_prefix(1);
    }
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r')) {
        text.remove_suffix(1);
    }
    return text;
}

// 行のコメント（`#` から後ろ）を除いて、前後の空白を除いたもの。文字列の中の `#` は気にしない
// （表の見出しとキーの有無を見分けるのに使うだけ）。
std::string_view content_of(std::string_view line) {
    if (const std::size_t hash = line.find('#'); hash != std::string_view::npos) {
        line = line.substr(0, hash);
    }
    return trim(line);
}

// vcpkg のライブラリの名前（英小文字・数字を `-` でつないだもの）として正しければ true。
bool is_valid_port_name(std::string_view name) {
    if (name.empty() || name.front() == '-' || name.back() == '-' || name.contains("--")) {
        return false;
    }
    return std::ranges::all_of(
        name, [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'; });
}

Diagnostic invalid(std::string message) {
    return Diagnostic::error(Code::InvalidManifest, std::move(message));
}

// kirsch パッケージの依存の行。誤りがあれば報告して nullopt。
std::optional<std::string> package_line(const AddRequest& request, const Manifest& manifest,
                                        diag::DiagnosticEngine& diagnostics) {
    if (!is_valid_package_name(request.name)) {
        diagnostics.report(
            invalid(i18n::format("パッケージの名前 `{}` が正しくない", request.name))
                .note(i18n::tr("英小文字・数字・`_` で、英小文字で始める（予約語は使えない）")));
        return std::nullopt;
    }
    if (std::ranges::any_of(manifest.dependencies,
                            [&](const Dependency& d) { return d.name == request.name; })) {
        diagnostics.report(invalid(
            i18n::format("依存 `{}` はすでに kirsch.toml の [dependencies] にある", request.name)));
        return std::nullopt;
    }
    if (request.git.empty() == request.path.empty()) {
        if (request.git.empty()) {
            diagnostics.report(
                invalid(i18n::format("依存 `{}` の取得元がない", request.name))
                    .note(i18n::tr(
                        "kirsch パッケージの置き場所はまだないので、名前だけでは取得できない"))
                    .help(i18n::format("`kirsch add {0} --git <URL>` か `kirsch add {0} --path "
                                       "<ディレクトリ>` と書く。C/C++ ライブラリなら "
                                       "`kirsch add --cpp {0}`",
                                       request.name)));
        } else {
            diagnostics.report(invalid(i18n::tr("`--git` と `--path` は一緒に書けない")));
        }
        return std::nullopt;
    }
    const int refs = (request.rev.empty() ? 0 : 1) + (request.tag.empty() ? 0 : 1) +
                     (request.branch.empty() ? 0 : 1);
    if (refs > 1 || (refs > 0 && request.git.empty())) {
        diagnostics.report(invalid(
            i18n::tr("`--rev` / `--tag` / `--branch` は、`--git` と一緒にどれか 1 つだけ書ける")));
        return std::nullopt;
    }
    if (!request.version.empty() || !request.features.empty()) {
        diagnostics.report(invalid(
            i18n::tr("`--version` と `--features` は C/C++ ライブラリ（`--cpp`）にだけ書ける")));
        return std::nullopt;
    }
    if (!request.path.empty()) {
        return std::format("{} = {{ path = {} }}", request.name, toml_string(request.path));
    }
    std::string line = std::format("{} = {{ git = {}", request.name, toml_string(request.git));
    if (!request.rev.empty()) {
        line += std::format(", rev = {}", toml_string(request.rev));
    } else if (!request.tag.empty()) {
        line += std::format(", tag = {}", toml_string(request.tag));
    } else if (!request.branch.empty()) {
        line += std::format(", branch = {}", toml_string(request.branch));
    }
    return line + " }";
}

// C/C++ ライブラリの依存の行。誤りがあれば報告して nullopt。
std::optional<std::string> cpp_line(const std::filesystem::path& root, const AddRequest& request,
                                    const Manifest& manifest, diag::DiagnosticEngine& diagnostics) {
    if (!request.git.empty() || !request.path.empty() || !request.rev.empty() ||
        !request.tag.empty() || !request.branch.empty()) {
        diagnostics.report(invalid(i18n::tr("C/C++ ライブラリ（`--cpp`）は vcpkg から取得するので、"
                                            "`--git` / `--path` などは書けない")));
        return std::nullopt;
    }
    if (!is_valid_port_name(request.name)) {
        diagnostics.report(
            invalid(i18n::format("C/C++ ライブラリの名前 `{}` が正しくない", request.name))
                .note(i18n::tr(
                    "vcpkg のライブラリの名前（英小文字・数字を `-` でつないだもの）を書く")));
        return std::nullopt;
    }
    if (std::ranges::any_of(manifest.cpp_dependencies,
                            [&](const CppDependency& d) { return d.name == request.name; })) {
        diagnostics.report(invalid(
            i18n::format("C/C++ ライブラリ `{}` はすでに kirsch.toml の [cpp.dependencies] にある",
                         request.name)));
        return std::nullopt;
    }
    std::string version = request.version;
    const std::optional<std::filesystem::path> vcpkg = vcpkg_root();
    std::error_code ec;
    if (vcpkg &&
        std::filesystem::is_regular_file(*vcpkg / "scripts" / "buildsystems" / "vcpkg.cmake", ec)) {
        if (!std::filesystem::is_directory(*vcpkg / "ports" / request.name, ec)) {
            diagnostics.report(
                Diagnostic::error(Code::CppDependencyFailed,
                                  i18n::format("vcpkg にライブラリ `{}` がない", request.name))
                    .help(i18n::tr("ライブラリの名前は https://vcpkg.io/en/packages で探せる")));
            return std::nullopt;
        }
        if (version.empty()) {
            const auto baseline = locked_vcpkg_baseline(root);
            version = vcpkg_port_version(*vcpkg, baseline ? *baseline : std::string{}, request.name)
                          .value_or("*");
        }
    }
    if (version.empty()) {
        version = "*";
    }
    if (request.features.empty()) {
        return std::format("{} = {}", request.name, toml_string(version));
    }
    std::string features;
    for (const std::string& feature : request.features) {
        features += features.empty() ? "" : ", ";
        features += toml_string(feature);
    }
    return std::format("{} = {{ version = {}, features = [{}] }}", request.name,
                       toml_string(version), features);
}

} // namespace

std::string insert_into_section(std::string_view text, std::string_view section,
                                std::string_view line) {
    const std::string header = std::format("[{}]", section);
    std::vector<std::string_view> lines;
    for (std::size_t begin = 0; begin < text.size();) {
        const std::size_t end = text.find('\n', begin);
        if (end == std::string_view::npos) {
            lines.push_back(text.substr(begin));
            break;
        }
        lines.push_back(text.substr(begin, end - begin));
        begin = end + 1;
    }
    std::optional<std::size_t> insert_after;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        if (content_of(lines.at(i)) != header) {
            continue;
        }
        insert_after = i;
        for (std::size_t j = i + 1; j < lines.size(); ++j) {
            const std::string_view content = content_of(lines.at(j));
            if (content.starts_with('[')) {
                break;
            }
            if (!content.empty()) {
                insert_after = j;
            }
        }
        break;
    }
    std::string out;
    if (!insert_after) {
        out = std::string{text};
        if (!out.empty() && !out.ends_with('\n')) {
            out += '\n';
        }
        if (!out.empty()) {
            out += '\n';
        }
        out += std::format("{}\n{}\n", header, line);
        return out;
    }
    for (std::size_t i = 0; i < lines.size(); ++i) {
        out += lines.at(i);
        if (i + 1 < lines.size() || text.ends_with('\n')) {
            out += '\n';
        }
        if (i == *insert_after) {
            if (!out.ends_with('\n')) {
                out += '\n';
            }
            out += line;
            out += '\n';
        }
    }
    return out;
}

std::optional<std::string> add_dependency(const std::filesystem::path& root,
                                          const AddRequest& request, source::SourceManager& sources,
                                          diag::DiagnosticEngine& diagnostics) {
    const std::filesystem::path path = root / "kirsch.toml";
    const std::optional<Manifest> manifest = load_manifest(path, sources, diagnostics);
    if (!manifest) {
        return std::nullopt;
    }
    std::optional<std::string> line = request.cpp ? cpp_line(root, request, *manifest, diagnostics)
                                                  : package_line(request, *manifest, diagnostics);
    if (!line) {
        return std::nullopt;
    }
    std::string old_text;
    {
        std::ifstream in{path, std::ios::binary};
        old_text.assign(std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{});
    }
    const std::string text =
        insert_into_section(old_text, request.cpp ? "cpp.dependencies" : "dependencies", *line);

    // 足した後の kirsch.toml が読めることを確かめる
    diag::DiagnosticEngine check;
    const auto id = sources.add_file(path.string() + i18n::tr("（書き換えた後）"), text);
    if (!id || !parse_manifest(sources.file(*id), check)) {
        diagnostics.report(
            invalid(
                i18n::tr(
                    "kirsch.toml に依存を加えられない（加えると kirsch.toml が正しくなくなる）"))
                .note(i18n::format("加えようとした行: {}", *line))
                .help(i18n::tr("kirsch.toml に手で書き加える")));
        return std::nullopt;
    }
    std::ofstream out{path, std::ios::binary | std::ios::trunc};
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    out.close();
    if (!out) {
        diagnostics.report(Diagnostic::error(Code::CannotWriteFile,
                                             i18n::format("{} を書き込めない", path.string())));
        return std::nullopt;
    }
    return line;
}

} // namespace kirsch::driver
