#pragma once

// LSP のドキュメントの URI（`file:///home/me/app/src/main.kirsch`）とファイルのパスの変換。

#include <optional>
#include <string>
#include <string_view>

namespace kirsch::lsp {

// `file://` の URI をパスにする（`%XX` を元に戻す）。file でない URI、ホスト名の付いた URI、
// 壊れた `%XX` を含む URI は nullopt。
[[nodiscard]] std::optional<std::string> uri_to_path(std::string_view uri);

// 絶対パスを `file://` の URI にする。英数字と `-._~/` 以外は `%XX` にする。
[[nodiscard]] std::string path_to_uri(std::string_view path);

} // namespace kirsch::lsp
