#pragma once

// LSP サーバー（`kirsch lsp`。docs/tech-stack.md §5.1）。
//
// Server はメッセージを 1 つずつ受け取り、送り返すメッセージ（応答と通知）を返す。
// 入出力から切り離してあるので、単体テストではメッセージを直接渡して確かめる。
//
// JSON は nlohmann/json を JSON_NOEXCEPTION で使う。型を確かめずに値を取り出すと
// プログラムが止まるので、クライアントから来た値は必ず is_string() などで確かめてから使う。

#include "lsp/analysis.hpp"
#include "lsp/position.hpp"
#include "source/source_manager.hpp"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <iosfwd>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace kirsch::lsp {

using Json = nlohmann::json;

// JSON-RPC と LSP のエラーコード。
enum class ErrorCode : std::int32_t {
    ParseError = -32700,
    InvalidRequest = -32600,
    MethodNotFound = -32601,
    InvalidParams = -32602,
    ServerNotInitialized = -32002,
    RequestFailed = -32803,
};

// エディタで開いているファイル。
struct Document {
    std::string text;
    std::int64_t version = 0;
};

class Server {
public:
    // message を処理する。message が JSON として読めなかったときは discarded の値を渡す
    // （Json::parse(text, nullptr, false) の結果をそのまま渡せる）。
    [[nodiscard]] std::vector<Json> handle(const Json& message);

    // exit の通知を受け取ったか。受け取ったらサーバーを終える。
    [[nodiscard]] bool exited() const { return state_ == State::Exited; }

    // 終了コード。shutdown の後の exit なら 0、それ以外は 1（LSP の決まり）。
    [[nodiscard]] int exit_code() const { return shutdown_requested_ ? 0 : 1; }

    [[nodiscard]] PositionEncoding encoding() const { return encoding_; }

    // 開いているファイル。開いていなければ nullptr。
    [[nodiscard]] const Document* document(std::string_view uri) const;

private:
    enum class State : std::uint8_t {
        Uninitialized, // initialize の前
        Running,
        ShuttingDown, // shutdown の後、exit の前
        Exited,
    };

    void handle_request(const Json& id, std::string_view method, const Json& params,
                        std::vector<Json>& out);
    void handle_notification(std::string_view method, const Json& params, std::vector<Json>& out);

    [[nodiscard]] Json initialize(const Json& params);
    // textDocument/formatting。結果（TextEdit の配列か null）か、エラーの応答を返す。
    [[nodiscard]] Json formatting(const Json& id, const Json& params);
    // textDocument/hover。結果（Hover か null）か、エラーの応答を返す。
    [[nodiscard]] Json hover(const Json& id, const Json& params);
    // 以下も同じく、応答（結果かエラー）を返す。
    // textDocument/definition: Location か null。
    [[nodiscard]] Json definition(const Json& id, const Json& params);
    // textDocument/references: Location の配列。
    [[nodiscard]] Json references(const Json& id, const Json& params);
    // textDocument/documentHighlight: DocumentHighlight の配列。
    [[nodiscard]] Json document_highlight(const Json& id, const Json& params);
    // textDocument/documentSymbol: DocumentSymbol の配列。
    [[nodiscard]] Json document_symbol(const Json& id, const Json& params);
    // textDocument/prepareRename: { range, placeholder } か null。
    [[nodiscard]] Json prepare_rename(const Json& id, const Json& params);
    // textDocument/rename: WorkspaceEdit。
    [[nodiscard]] Json rename(const Json& id, const Json& params);
    // textDocument/completion: CompletionItem の配列。
    [[nodiscard]] Json completion(const Json& id, const Json& params);

    // 最後の解析の結果のうち、uri のファイルを含むもの。
    struct Located {
        const Snapshot* snapshot = nullptr;
        const source::SourceFile* file = nullptr;
    };

    [[nodiscard]] std::optional<Located> locate(std::string_view uri) const;
    // 開いた・変えた・閉じたファイルの URI を返す（params が壊れていれば空）。
    [[nodiscard]] std::string did_open(const Json& params);
    [[nodiscard]] std::string did_change(const Json& params);
    [[nodiscard]] std::string did_close(const Json& params);

    // uri のファイルを含むプログラムを解析し、診断の通知（publishDiagnostics）を out に足す。
    // closed なら、そのファイルを閉じた後の解析（単独のファイルなら診断を消すだけ）。
    void analyze(const std::string& uri, bool closed, std::vector<Json>& out);

    State state_ = State::Uninitialized;
    bool shutdown_requested_ = false;
    PositionEncoding encoding_ = PositionEncoding::Utf16;
    std::map<std::string, Document, std::less<>> documents_;
    Analyzer analyzer_;
    // 解析の単位（AnalysisResult::key）→ 最後の解析の結果
    std::map<std::string, Snapshot> snapshots_;
    // 解析の単位 → 診断を送った URI（次の解析で診断がなくなったら、空の診断を送って消す）
    std::map<std::string, std::set<std::string>> published_;
};

// in からメッセージを読み、Server で処理して out に書く。exit を受け取るか入力が終わるまで続け、
// 終了コードを返す（exit の前に入力が終わったら 1）。
[[nodiscard]] int run(std::istream& in, std::ostream& out);

} // namespace kirsch::lsp
