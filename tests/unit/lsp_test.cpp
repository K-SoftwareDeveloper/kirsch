// LSP サーバー（kirsch lsp）のテスト: 通信路、位置の変換、URI、メッセージの処理。
#include "lsp/json_rpc.hpp"
#include "lsp/position.hpp"
#include "lsp/server.hpp"
#include "lsp/uri.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

using kirsch::lsp::Json;
using kirsch::lsp::LineIndex;
using kirsch::lsp::Position;
using kirsch::lsp::PositionEncoding;
using kirsch::lsp::ReadError;
using kirsch::lsp::Server;

namespace {

std::string frame(const std::string& body) {
    return "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
}

Json request(std::int64_t id, const std::string& method, Json params = Json::object()) {
    return Json::object(
        {{"jsonrpc", "2.0"}, {"id", id}, {"method", method}, {"params", std::move(params)}});
}

Json notification(const std::string& method, Json params = Json::object()) {
    return Json::object({{"jsonrpc", "2.0"}, {"method", method}, {"params", std::move(params)}});
}

// initialize を済ませたサーバー。utf8 なら UTF-8 の位置を扱えるクライアントとして振る舞う。
void initialize(Server& server, bool utf8 = false) {
    Json params = Json::parse(
        utf8 ? R"({"capabilities":{"general":{"positionEncodings":["utf-8","utf-16"]}}})"
             : R"({"capabilities":{}})");
    const auto out = server.handle(request(1, "initialize", params));
    REQUIRE(out.size() == 1);
    REQUIRE(out.front().contains("result"));
    (void)server.handle(notification("initialized"));
}

Json open_params(const std::string& uri, const std::string& text) {
    const Json doc =
        Json::object({{"uri", uri}, {"languageId", "kirsch"}, {"version", 1}, {"text", text}});
    return Json::object({{"textDocument", doc}});
}

std::int64_t error_code(const Json& message) {
    REQUIRE(message.contains("error"));
    return message.at("error").at("code").get<std::int64_t>();
}

} // namespace

// --- 通信路 -------------------------------------------------------------------------------

TEST_CASE("lsp: Content-Length のヘッダでメッセージを読む", "[lsp]") {
    std::istringstream in{frame(R"({"a":1})") + "content-length: 2\r\nContent-Type: x\r\n\r\n{}"};
    auto first = kirsch::lsp::read_message(in);
    REQUIRE(first);
    CHECK(*first == R"({"a":1})");
    auto second = kirsch::lsp::read_message(in);
    REQUIRE(second);
    CHECK(*second == "{}");
    auto end = kirsch::lsp::read_message(in);
    REQUIRE_FALSE(end);
    CHECK(end.error() == ReadError::EndOfInput);
}

TEST_CASE("lsp: 改行が \\n だけのヘッダも読む", "[lsp]") {
    std::istringstream in{"Content-Length: 2\n\n{}"};
    auto body = kirsch::lsp::read_message(in);
    REQUIRE(body);
    CHECK(*body == "{}");
}

TEST_CASE("lsp: 壊れたヘッダ", "[lsp]") {
    for (const char* text : {
             "Content-Type: x\r\n\r\n{}",
             "Content-Length: abc\r\n\r\n",
             "no colon\r\n\r\n",
             "Content-Length: 10\r\n\r\n{}",
             "Content-Length: 999999999999\r\n\r\n",
         }) {
        std::istringstream in{text};
        auto body = kirsch::lsp::read_message(in);
        REQUIRE_FALSE(body);
        CHECK(body.error() == ReadError::BadHeader);
    }
}

TEST_CASE("lsp: メッセージを書く", "[lsp]") {
    std::ostringstream out;
    kirsch::lsp::write_message(out, R"({"id":1})");
    CHECK(out.str() == "Content-Length: 8\r\n\r\n{\"id\":1}");
}

// --- 位置の変換 ---------------------------------------------------------------------------

TEST_CASE("lsp: ASCII の位置とオフセット", "[lsp]") {
    const LineIndex index{"ab\ncd\r\nef\rgh"};
    CHECK(index.line_count() == 4);
    for (const auto encoding : {PositionEncoding::Utf8, PositionEncoding::Utf16}) {
        CHECK(index.position(0, encoding) == Position{0, 0});
        CHECK(index.position(4, encoding) == Position{1, 1});
        CHECK(index.position(7, encoding) == Position{2, 0});
        CHECK(index.position(10, encoding) == Position{3, 0});
        CHECK(index.position(12, encoding) == Position{3, 2});
        CHECK(index.offset({1, 1}, encoding) == 4);
        CHECK(index.offset({3, 2}, encoding) == 12);
    }
}

TEST_CASE("lsp: 改行の上や行の外の位置", "[lsp]") {
    const LineIndex index{"ab\r\ncd"};
    // "\r" の位置は行の終わり
    CHECK(index.position(2, PositionEncoding::Utf16) == Position{0, 2});
    CHECK(index.position(3, PositionEncoding::Utf16) == Position{0, 2});
    // 行の長さを超える文字位置は行の終わり、行の数を超える行はテキストの終わり
    CHECK(index.offset({0, 99}, PositionEncoding::Utf16) == 2);
    CHECK(index.offset({9, 0}, PositionEncoding::Utf16) == 6);
    // テキストの大きさを超えるオフセットは終わり
    CHECK(index.position(99, PositionEncoding::Utf16) == Position{1, 2});
}

TEST_CASE("lsp: マルチバイト文字の位置（UTF-8 と UTF-16）", "[lsp]") {
    // "あ" は 3 バイト・UTF-16 で 1、"😀" は 4 バイト・UTF-16 で 2
    const std::string text = "aあ😀b";
    const LineIndex index{text};
    CHECK(index.position(1, PositionEncoding::Utf16) == Position{0, 1});
    CHECK(index.position(4, PositionEncoding::Utf16) == Position{0, 2});
    CHECK(index.position(8, PositionEncoding::Utf16) == Position{0, 4});
    CHECK(index.position(8, PositionEncoding::Utf8) == Position{0, 8});
    CHECK(index.offset({0, 4}, PositionEncoding::Utf16) == 8);
    CHECK(index.offset({0, 8}, PositionEncoding::Utf8) == 8);
    // 文字の途中はその文字の先頭
    CHECK(index.position(2, PositionEncoding::Utf16) == Position{0, 1});
    CHECK(index.offset({0, 3}, PositionEncoding::Utf16) == 4);
    CHECK(index.offset({0, 2}, PositionEncoding::Utf8) == 1);
}

// --- URI ----------------------------------------------------------------------------------

TEST_CASE("lsp: URI とパス", "[lsp]") {
    CHECK(kirsch::lsp::uri_to_path("file:///home/me/a%20b/%E3%81%82.ks") == "/home/me/a b/あ.ks");
    CHECK(kirsch::lsp::uri_to_path("file://localhost/tmp/x.ks") == "/tmp/x.ks");
    CHECK_FALSE(kirsch::lsp::uri_to_path("untitled:Untitled-1"));
    CHECK_FALSE(kirsch::lsp::uri_to_path("file://server/share/x.ks"));
    CHECK_FALSE(kirsch::lsp::uri_to_path("file:///bad%zz"));
    CHECK(kirsch::lsp::path_to_uri("/home/me/a b/あ.ks") == "file:///home/me/a%20b/%E3%81%82.ks");
}

// --- メッセージの処理 -----------------------------------------------------------------------

TEST_CASE("lsp: initialize で機能を伝える", "[lsp]") {
    Server server;
    const auto out = server.handle(request(1, "initialize", Json::parse(R"({"capabilities":{}})")));
    REQUIRE(out.size() == 1);
    CHECK(out.front().at("id") == 1);
    const Json& caps = out.front().at("result").at("capabilities");
    CHECK(caps.at("positionEncoding") == "utf-16");
    CHECK(caps.at("textDocumentSync").at("change") == 1);
    CHECK(caps.at("textDocumentSync").at("openClose") == true);
    CHECK(out.front().at("result").at("serverInfo").at("name") == "kirsch");
    CHECK(server.encoding() == PositionEncoding::Utf16);
}

TEST_CASE("lsp: UTF-8 を扱えるクライアントには UTF-8 を選ぶ", "[lsp]") {
    Server server;
    initialize(server, true);
    CHECK(server.encoding() == PositionEncoding::Utf8);
}

TEST_CASE("lsp: initialize の前の要求はエラー", "[lsp]") {
    Server server;
    const auto out = server.handle(request(7, "textDocument/hover"));
    REQUIRE(out.size() == 1);
    CHECK(out.front().at("id") == 7);
    CHECK(error_code(out.front()) == -32002);
}

TEST_CASE("lsp: shutdown と exit", "[lsp]") {
    Server server;
    initialize(server);
    auto out = server.handle(request(2, "shutdown"));
    REQUIRE(out.size() == 1);
    CHECK(out.front().at("result").is_null());
    // shutdown の後の要求はエラー
    out = server.handle(request(3, "textDocument/hover"));
    REQUIRE(out.size() == 1);
    CHECK(error_code(out.front()) == -32600);
    CHECK_FALSE(server.exited());
    out = server.handle(notification("exit"));
    CHECK(out.empty());
    CHECK(server.exited());
    CHECK(server.exit_code() == 0);
}

TEST_CASE("lsp: shutdown なしの exit は終了コード 1", "[lsp]") {
    Server server;
    initialize(server);
    (void)server.handle(notification("exit"));
    CHECK(server.exited());
    CHECK(server.exit_code() == 1);
}

TEST_CASE("lsp: 壊れたメッセージと知らない要求", "[lsp]") {
    Server server;
    initialize(server);
    auto out = server.handle(Json::parse("{not json", nullptr, false));
    REQUIRE(out.size() == 1);
    CHECK(out.front().at("id").is_null());
    CHECK(error_code(out.front()) == -32700);

    out = server.handle(Json::parse(R"({"jsonrpc":"2.0","params":{}})"));
    REQUIRE(out.size() == 1);
    CHECK(error_code(out.front()) == -32600);

    out = server.handle(Json::parse(R"({"jsonrpc":"2.0","id":[1],"method":"x"})"));
    REQUIRE(out.size() == 1);
    CHECK(error_code(out.front()) == -32600);

    out = server.handle(request(5, "workspace/unknown"));
    REQUIRE(out.size() == 1);
    CHECK(out.front().at("id") == 5);
    CHECK(error_code(out.front()) == -32601);

    // 知らない通知と、型の違う params は黙って無視する
    CHECK(server.handle(notification("$/cancelRequest")).empty());
    CHECK(server.handle(notification("textDocument/didOpen", Json::parse("[1,2]"))).empty());
    CHECK(server
              .handle(notification("textDocument/didOpen",
                                   Json::parse(R"({"textDocument":{"uri":3,"text":[]}})")))
              .empty());
}

TEST_CASE("lsp: ドキュメントを開く・変える・閉じる", "[lsp]") {
    Server server;
    initialize(server);
    const std::string uri = "file:///tmp/a.ks";
    (void)server.handle(notification("textDocument/didOpen", open_params(uri, "void main() {}\n")));
    REQUIRE(server.document(uri) != nullptr);
    CHECK(server.document(uri)->text == "void main() {}\n");
    CHECK(server.document(uri)->version == 1);

    // 全文の置き換え
    (void)server.handle(notification("textDocument/didChange", Json::parse(R"({
        "textDocument": {"uri": "file:///tmp/a.ks", "version": 2},
        "contentChanges": [{"text": "int x = 1;\n"}]})")));
    CHECK(server.document(uri)->text == "int x = 1;\n");
    CHECK(server.document(uri)->version == 2);

    // 範囲の置き換え（UTF-16 の位置）
    (void)server.handle(notification("textDocument/didChange", Json::parse(R"({
        "textDocument": {"uri": "file:///tmp/a.ks", "version": 3},
        "contentChanges": [{"range": {"start": {"line": 0, "character": 8},
                                      "end": {"line": 0, "character": 9}},
                            "text": "42"}]})")));
    CHECK(server.document(uri)->text == "int x = 42;\n");

    (void)server.handle(notification(
        "textDocument/didClose", Json::parse(R"({"textDocument":{"uri":"file:///tmp/a.ks"}})")));
    CHECK(server.document(uri) == nullptr);
}

TEST_CASE("lsp: run は exit まで読み、応答を書く", "[lsp]") {
    std::string input;
    input += frame(request(1, "initialize", Json::parse(R"({"capabilities":{}})")).dump());
    input += frame(notification("initialized").dump());
    input += frame(request(2, "shutdown").dump());
    input += frame(notification("exit").dump());
    std::istringstream in{input};
    std::ostringstream out;
    CHECK(kirsch::lsp::run(in, out) == 0);

    std::istringstream replies{out.str()};
    auto first = kirsch::lsp::read_message(replies);
    REQUIRE(first);
    CHECK(Json::parse(*first).at("id") == 1);
    auto second = kirsch::lsp::read_message(replies);
    REQUIRE(second);
    CHECK(Json::parse(*second).at("id") == 2);
    CHECK_FALSE(kirsch::lsp::read_message(replies));
}

TEST_CASE("lsp: exit の前に入力が終わったら終了コード 1", "[lsp]") {
    std::istringstream in{
        frame(request(1, "initialize", Json::parse(R"({"capabilities":{}})")).dump())};
    std::ostringstream out;
    CHECK(kirsch::lsp::run(in, out) == 1);
}
