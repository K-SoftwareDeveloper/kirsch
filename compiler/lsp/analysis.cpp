#include "lsp/analysis.hpp"

#include "diag/code.hpp"
#include "diag/diagnostic.hpp"
#include "driver/bundled.hpp"
#include "driver/compile.hpp"
#include "driver/deps.hpp"
#include "driver/manifest.hpp"
#include "lsp/position.hpp"
#include "lsp/uri.hpp"
#include "source/source_manager.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <ranges>
#include <sstream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace kirsch::lsp {
namespace {

using Json = nlohmann::json;

std::filesystem::path normal_absolute(const std::filesystem::path& path) {
    std::error_code ec;
    std::filesystem::path absolute = std::filesystem::absolute(path, ec);
    if (ec) {
        absolute = path;
    }
    return absolute.lexically_normal();
}

std::optional<std::string> read_file(const std::filesystem::path& path) {
    const std::ifstream in{path, std::ios::binary};
    if (!in) {
        return std::nullopt;
    }
    std::ostringstream out;
    out << in.rdbuf();
    return std::move(out).str();
}

// path が dir の中（dir 自身を除く）にあれば true。どちらも正規化した絶対パスであること。
bool is_inside(const std::filesystem::path& path, const std::filesystem::path& dir) {
    const auto [dir_end, path_it] = std::ranges::mismatch(dir, path);
    return dir_end == dir.end() && path_it != path.end();
}

// dir の下の .kirsch ファイルすべて（名前の順）。
std::vector<std::filesystem::path> source_files(const std::filesystem::path& dir) {
    std::vector<std::filesystem::path> files;
    std::error_code ec;
    for (auto it = std::filesystem::recursive_directory_iterator(dir, ec);
         !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
        if (it->is_regular_file(ec) && it->path().extension() == kirsch::source::kExtension) {
            files.push_back(it->path());
        }
    }
    std::ranges::sort(files);
    return files;
}

Json lsp_range(const LineIndex& index, source::Span span, PositionEncoding encoding) {
    const Position start = index.position(span.begin, encoding);
    const Position end = index.position(span.end, encoding);
    return Json::object({
        {"start", Json::object({{"line", start.line}, {"character", start.character}})},
        {"end", Json::object({{"line", end.line}, {"character", end.character}})},
    });
}

} // namespace

std::string file_uri(const source::SourceFile& file) {
    return path_to_uri(normal_absolute(file.path()).string());
}

void add_lsp_diagnostics(const std::vector<diag::Diagnostic>& diagnostics,
                         const source::SourceManager& sources, PositionEncoding encoding,
                         const std::string& fallback_uri, std::map<std::string, Json>& out) {
    // ファイルごとの行の索引（ファイルの内容は sources が持っている）
    std::map<source::FileId, LineIndex> indexes;
    const auto index_of = [&](source::FileId id) -> const LineIndex& {
        auto it = indexes.find(id);
        if (it == indexes.end()) {
            it = indexes.emplace(id, LineIndex{sources.file(id).text()}).first;
        }
        return it->second;
    };
    const auto uri_of = [&](source::FileId id) { return file_uri(sources.file(id)); };

    for (const diag::Diagnostic& d : diagnostics) {
        const diag::Label* primary = d.primary_label();
        if (primary == nullptr && !d.labels.empty()) {
            primary = &d.labels.front();
        }

        std::string message = d.message;
        if (primary != nullptr && !primary->message.empty()) {
            message += "\n" + primary->message;
        }
        for (const diag::SubMessage& child : d.children) {
            message += child.kind == diag::SubMessage::Kind::Note ? "\nnote: " : "\nhelp: ";
            message += child.text;
        }

        Json related = Json::array();
        for (const diag::Label& label : d.labels) {
            if (&label == primary || label.message.empty()) {
                continue;
            }
            Json location = Json::object({
                {"uri", uri_of(label.span.file)},
                {"range", lsp_range(index_of(label.span.file), label.span, encoding)},
            });
            related.push_back(
                Json::object({{"location", std::move(location)}, {"message", label.message}}));
        }

        std::string uri = fallback_uri;
        // 位置のない診断はファイルの先頭に付ける
        const LineIndex empty_index{""};
        Json range = lsp_range(empty_index, source::Span(), encoding);
        if (primary != nullptr) {
            uri = uri_of(primary->span.file);
            range = lsp_range(index_of(primary->span.file), primary->span, encoding);
        }
        Json item = Json::object({
            {"range", std::move(range)},
            {"severity", d.severity == diag::Severity::Error ? 1 : 2},
            {"code", std::string{diag::code_id(d.code)}},
            {"source", "kirsch"},
            {"message", std::move(message)},
        });
        if (!related.empty()) {
            item.emplace("relatedInformation", std::move(related));
        }
        auto [it, inserted] = out.try_emplace(uri, Json::array());
        it->second.push_back(std::move(item));
    }
}

const Analyzer::Packages& Analyzer::project_packages(const std::filesystem::path& root,
                                                     PositionEncoding encoding) {
    const std::filesystem::path manifest_path = root / "kirsch.toml";
    std::string text = read_file(manifest_path).value_or("");
    if (const auto it = packages_.find(root);
        it != packages_.end() && it->second.manifest_text == text) {
        return it->second;
    }

    Packages result;
    result.manifest_text = std::move(text);
    source::SourceManager sources;
    diag::DiagnosticEngine diagnostics;
    std::optional<std::vector<driver::Package>> packages;
    if (const auto manifest = driver::load_manifest(manifest_path, sources, diagnostics)) {
        packages = driver::resolve_packages(root, *manifest, sources, diagnostics);
        std::vector<driver::CppDependency> cpp_dependencies;
        std::vector<driver::SystemDependency> system_dependencies;
        if (packages && !driver::add_bundled_packages(*packages, cpp_dependencies,
                                                      system_dependencies, sources, diagnostics)) {
            packages.reset();
        }
    }
    // kirsch.toml が読めない、依存を用意できないときは、依存なしで src/ だけを解析する
    result.packages = packages.value_or(std::vector<driver::Package>{
        {.name = {}, .src_dir = root / "src", .dependencies = {}},
    });
    add_lsp_diagnostics(diagnostics.diagnostics(), sources, encoding,
                        path_to_uri(manifest_path.string()), result.diagnostics);
    return packages_.insert_or_assign(root, std::move(result)).first->second;
}

AnalysisResult Analyzer::analyze(const std::filesystem::path& path,
                                 const std::map<std::filesystem::path, std::string>& open,
                                 PositionEncoding encoding) {
    const std::filesystem::path file = normal_absolute(path);
    const std::string file_uri = path_to_uri(file.string());

    AnalysisResult result;
    driver::ProgramOptions options;
    for (const auto& [open_path, text] : open) {
        options.overlays.emplace(normal_absolute(open_path), text);
    }

    std::vector<driver::Package> packages;
    std::filesystem::path root_file = file;
    const auto root = driver::find_project_root(file.parent_path());
    // 診断・ホバーの言語は、そのファイルのプロジェクトの kirsch.toml の lang で決める
    driver::use_project_language(root);
    const std::filesystem::path src_dir =
        root ? normal_absolute(*root / "src") : std::filesystem::path{};
    if (root && is_inside(file, src_dir)) {
        const std::filesystem::path project_root = normal_absolute(*root);
        result.key = project_root.string();
        const Packages& project = project_packages(project_root, encoding);
        packages = project.packages;
        for (const auto& [uri, items] : project.diagnostics) {
            result.diagnostics.insert_or_assign(uri, items);
        }
        // 入口は src/main.kirsch、なければ src/lib.kirsch、どちらもなければこのファイル
        const auto exists = [&](const std::filesystem::path& p) {
            std::error_code ec;
            return std::filesystem::is_regular_file(p, ec) || options.overlays.contains(p);
        };
        if (exists(src_dir / kirsch::source::kMainFile)) {
            root_file = src_dir / kirsch::source::kMainFile;
        } else if (exists(src_dir / kirsch::source::kLibFile)) {
            root_file = src_dir / kirsch::source::kLibFile;
        }
        // import されていないファイルも解析する（開いているが保存していないファイルも）
        options.extra_modules = source_files(src_dir);
        for (const auto& open_path : options.overlays | std::views::keys) {
            if (open_path.extension() == kirsch::source::kExtension &&
                is_inside(open_path, src_dir) &&
                std::ranges::find(options.extra_modules, open_path) ==
                    options.extra_modules.end()) {
                options.extra_modules.push_back(open_path);
            }
        }
    } else {
        result.key = file.string();
        packages.push_back({.name = {}, .src_dir = file.parent_path(), .dependencies = {}});
    }

    auto sources = std::make_unique<source::SourceManager>();
    diag::DiagnosticEngine diagnostics;
    auto program = driver::analyze_program(packages, root_file, *sources, diagnostics, options);
    add_lsp_diagnostics(diagnostics.diagnostics(), *sources, encoding, file_uri,
                        result.diagnostics);
    result.diagnostics.try_emplace(file_uri, Json::array());
    result.snapshot = Snapshot{.sources = std::move(sources), .program = std::move(program)};
    return result;
}

} // namespace kirsch::lsp
