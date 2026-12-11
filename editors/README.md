# エディタ

kirsch はどのエディタでも、次の 2 つを組み合わせて使います。

- **言語サーバー `kirsch lsp`** — kirsch に組み込み。LSP に対応したエディタなら、起動するコマンドを
  `kirsch lsp` にするだけで使えます
- **色付け** — VS Code は TextMate 文法、それ以外は tree-sitter 文法（[tree-sitter-kirsch](tree-sitter-kirsch)）

## `kirsch lsp` でできること

| 機能 | LSP のメソッド |
|---|---|
| 書き間違いの波線（保存しなくても、打つたびに調べる） | `textDocument/publishDiagnostics` |
| 整形（`kirsch fmt` と同じ） | `textDocument/formatting` |
| ホバー（式の型、宣言の形） | `textDocument/hover` |
| 定義へ移動 | `textDocument/definition` |
| 参照の一覧 | `textDocument/references` |
| 同じ名前のハイライト | `textDocument/documentHighlight` |
| 名前の変更（リネーム） | `textDocument/prepareRename`、`textDocument/rename` |
| 補完（`.` の後のメンバ、その位置で使える名前、キーワード） | `textDocument/completion` |
| ドキュメントシンボル（アウトライン） | `textDocument/documentSymbol` |

`kirsch.toml` のあるプロジェクトでは、プロジェクト全体（`src/` のファイルすべてと依存する
パッケージ）を解析するので、定義へ移動・参照・リネームはモジュールをまたいで働きます。
リネームは自分のプロジェクトのファイルだけを書き換え、`extern cpp` で宣言したものと、
ほかのパッケージで宣言したものは名前を変えられません。

## エディタごとの設定

| エディタ | 言語サーバー | 色付け | 設定 |
|---|---|---|---|
| VS Code | ✓ | TextMate | [vscode](vscode)（拡張） |
| Neovim 0.11 以降 | ✓ | tree-sitter | [neovim](neovim) |
| Helix | ✓ | tree-sitter | [helix](helix) |
| Emacs 29 以降 | ✓（Eglot） | 正規表現 | [emacs](emacs) |

ほかのエディタでも、LSP のクライアントがあれば `kirsch lsp`（標準入出力）を起動するように
設定すれば使えます。tree-sitter に対応したエディタなら、色付けに
[tree-sitter-kirsch](tree-sitter-kirsch) を使えます。
