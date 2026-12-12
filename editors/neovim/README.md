# kirx for Neovim

Neovim 0.11 以降で kirx を書くための設定です。言語サーバー（`kirx lsp`）は Neovim に
組み込みの LSP クライアントで、色付けは tree-sitter（[editors/tree-sitter-kirx](../tree-sitter-kirx)）で行います。

## 言語サーバー

[kirx.lua](kirx.lua) を `~/.config/nvim/plugin/kirx.lua` に置くか、中身を `init.lua` に
貼り付けます。`.kirx` を開くと `kirx lsp` が起動し、次のものが使えます。

| 機能 | 使い方（Neovim 0.11 の既定のキー） |
|---|---|
| 書き間違いの波線 | 打つたびに出る。`]d` / `[d` で移動 |
| ホバー（型・宣言の形） | `K` |
| 定義へ移動 | `<C-]>`、または `:lua vim.lsp.buf.definition()` |
| 参照の一覧 | `grr` |
| 名前の変更（リネーム） | `grn` |
| 補完 | 挿入モードで `<C-x><C-o>`（`vim.lsp.completion.enable()` で自動にもできる） |
| ドキュメントシンボル | `gO` |
| 整形（`kirx fmt` と同じ） | `:lua vim.lsp.buf.format()` |

`kirx` が `PATH` にないときは、`cmd` にフルパスを書きます。

## 色付け（tree-sitter）

パーサーを作って、Neovim が探す場所に置きます。C コンパイラが要ります。

```sh
git clone https://github.com/K-SoftwareDeveloper/kirsch
cd kirx/editors/tree-sitter-kirx
mkdir -p ~/.local/share/nvim/site/parser ~/.local/share/nvim/site/queries/kirx
cc -shared -fPIC -O2 -Isrc src/parser.c src/scanner.c -o ~/.local/share/nvim/site/parser/kirx.so
cp queries/*.scm ~/.local/share/nvim/site/queries/kirx/
```

kirx.lua の `vim.treesitter.start` が、パーサーがあれば色を付けます。kirx を新しくしたら、
同じ手順でパーサーとクエリを入れ直してください。

[nvim-treesitter](https://github.com/nvim-treesitter/nvim-treesitter) を使っているなら、
パーサーの場所として `https://github.com/K-SoftwareDeveloper/kirsch` の
`editors/tree-sitter-kirx` を登録しても入れられます（登録のしかたは nvim-treesitter の版によって
違うので、その README を見てください）。
