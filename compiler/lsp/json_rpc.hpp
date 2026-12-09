#pragma once

// LSP の通信路: 標準入出力の JSON-RPC 2.0（docs/tech-stack.md §5.1）。
//
// 1 つのメッセージは、ヘッダ（`Content-Length: <バイト数>\r\n` など）と空行のあとに、
// その長さの JSON の本文が続く。ここではヘッダを読み書きして本文を取り出すだけで、
// JSON の中身は見ない。

#include <cstdint>
#include <expected>
#include <iosfwd>
#include <string>
#include <string_view>

namespace kirsch::lsp {

enum class ReadError : std::uint8_t {
    EndOfInput, // メッセージの始まる前に入力が終わった（クライアントが閉じた）
    BadHeader,  // ヘッダが壊れている、Content-Length がない・大きすぎる、本文の途中で終わった
};

// 本文の大きさの上限。これより大きいメッセージは壊れているものとして扱う。
inline constexpr std::uint32_t kMaxMessageSize = 64U * 1024U * 1024U;

// in から 1 つのメッセージを読み、本文を返す。
// ヘッダの行は "\r\n" で終わる（"\n" だけでも受け付ける）。ヘッダ名の大文字・小文字は区別しない。
// Content-Length 以外のヘッダ（Content-Type）は読み飛ばす。
[[nodiscard]] std::expected<std::string, ReadError> read_message(std::istream& in);

// body を 1 つのメッセージとして out に書き、flush する。
void write_message(std::ostream& out, std::string_view body);

} // namespace kirsch::lsp
