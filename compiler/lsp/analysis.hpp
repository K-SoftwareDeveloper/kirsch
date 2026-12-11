#pragma once

// LSP のための解析（docs/tech-stack.md §5.1）。
//
// 開いているファイルを含むプログラムを、エディタの内容（保存していないものも）で意味解析し、
// 診断を LSP の形（Diagnostic の配列）にする。
//
// 解析の単位:
//   - ファイルから親へ kirsch.toml を探し、見つかって、ファイルがそのプロジェクトの src/ の中に
//     あれば、プロジェクト全体（src/ の .kirsch すべてと依存するパッケージ）を解析する
//   - そうでなければ、そのファイル 1 つを入口として解析する（import は同じディレクトリから探す）

#include "driver/compile.hpp"
#include "lsp/position.hpp"
#include "source/source_manager.hpp"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace kirsch::lsp {

// 1 回の解析の結果。ホバーなどで使うので、ソースと AST と意味解析の結果を一緒に持つ。
struct Snapshot {
    std::unique_ptr<source::SourceManager> sources;
    std::unique_ptr<driver::ProgramAnalysis> program;
};

struct AnalysisResult {
    // 解析の単位を表すキー（プロジェクトのルートか、単独のファイルのパス）。
    std::string key;
    // URI → LSP の Diagnostic の配列。解析を頼んだファイルは、診断がなくても（空の配列で）入る。
    std::map<std::string, nlohmann::json> diagnostics;
    Snapshot snapshot;
};

class Analyzer {
public:
    // path（絶対パスの .kirsch ファイル）を含むプログラムを解析する。open は開いているファイル
    // （絶対パス → 内容）で、ディスクの代わりに使う。
    [[nodiscard]] AnalysisResult analyze(const std::filesystem::path& path,
                                         const std::map<std::filesystem::path, std::string>& open,
                                         PositionEncoding encoding);

private:
    // プロジェクトのパッケージの一覧。kirsch.toml の内容が変わるまで使い回す
    // （依存の取得は時間がかかることがあるので、変更のたびにはしない）。
    struct Packages {
        std::string manifest_text;
        std::vector<driver::Package> packages;
        // kirsch.toml を読んだときの診断（URI → Diagnostic の配列）。
        std::map<std::string, nlohmann::json> diagnostics;
    };

    const Packages& project_packages(const std::filesystem::path& root, PositionEncoding encoding);

    std::map<std::filesystem::path, Packages> packages_;
};

// ソースファイルの URI（正規化した絶対パスの file URI）。
[[nodiscard]] std::string file_uri(const source::SourceFile& file);

// 診断の一覧を、ファイルごとの LSP の Diagnostic の配列にする。ソースの位置を持たない診断は
// fallback_uri のファイルの先頭に付ける。
void add_lsp_diagnostics(const std::vector<diag::Diagnostic>& diagnostics,
                         const source::SourceManager& sources, PositionEncoding encoding,
                         const std::string& fallback_uri,
                         std::map<std::string, nlohmann::json>& out);

} // namespace kirsch::lsp
