#pragma once

// LSP サーバー（`kirsch lsp`。docs/tech-stack.md §5.1）。
//
// Server はメッセージを 1 つずつ受け取り、送り返すメッセージ（応答と通知）を返す。
// 入出力から切り離してあるので、単体テストではメッセージを直接渡して確かめる。
//
// JSON は nlohmann/json を JSON_NOEXCEPTION で使う。型を確かめずに値を取り出すと
// プログラムが止まるので、クライアントから来た値は必ず is_string() などで確かめてから使う。

#include "lsp/position.hpp"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <iosfwd>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace kirsch::lsp {

using Json = nlohmann::json;

// JSON-RPC と LSP のエラーコード。
enum class ErrorCode : std::int16_t {
    ParseError = -32700,
    InvalidRequest = -32600,
    MethodNotFound = -32601,
    InvalidParams = -32602,
    ServerNotInitialized = -32002,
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
    void handle_notification(std::string_view method, const Json& params);

    [[nodiscard]] Json initialize(const Json& params);
    void did_open(const Json& params);
    void did_change(const Json& params);
    void did_close(const Json& params);

    State state_ = State::Uninitialized;
    bool shutdown_requested_ = false;
    PositionEncoding encoding_ = PositionEncoding::Utf16;
    std::map<std::string, Document, std::less<>> documents_;
};

// in からメッセージを読み、Server で処理して out に書く。exit を受け取るか入力が終わるまで続け、
// 終了コードを返す（exit の前に入力が終わったら 1）。
[[nodiscard]] int run(std::istream& in, std::ostream& out);

} // namespace kirsch::lsp
