#pragma once

// LSP のドキュメントの URI（`file:///home/me/app/src/main.kirsch`）とファイルのパスの変換。
//
// Windows のパス `C:\me\main.kirsch` は `file:///C:/me/main.kirsch` にする。クライアントから来る
// `file:///c%3A/me/main.kirsch`（VS Code）も `c:\me\main.kirsch` に戻す。

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace kirsch::lsp {

// パスの書き方。ふつうは kirsch が動いている OS のもの（Native）を使う。単体テストでは、どの OS
// でも両方を確かめる。
enum class PathStyle : std::uint8_t { Native, Posix, Windows };

// `file://` の URI をパスにする（`%XX` を元に戻す）。file でない URI、ホスト名の付いた URI、
// 壊れた `%XX` を含む URI は nullopt。
[[nodiscard]] std::optional<std::string> uri_to_path(std::string_view uri,
                                                     PathStyle style = PathStyle::Native);

// 絶対パスを `file://` の URI にする。英数字と `-._~/` 以外は `%XX` にする（Windows のドライブ
// の `:` はそのまま）。
[[nodiscard]] std::string path_to_uri(std::string_view path, PathStyle style = PathStyle::Native);

} // namespace kirsch::lsp
