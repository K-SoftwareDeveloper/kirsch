# tree-sitter-kirsch

kirsch の [tree-sitter](https://tree-sitter.github.io/) 文法です。Neovim・Helix・Emacs・Zed など、
tree-sitter で色付けするエディタで使います（VS Code の拡張は TextMate 文法を使います）。

文法はコンパイラの構文解析（[compiler/parser/parser.cpp](../../compiler/parser/parser.cpp)）と
同じ形を目指していますが、色付け・折りたたみ・字下げのためのものです。書き間違いの検査は
`kirsch lsp` がします。

## ファイル

| ファイル | 中身 |
|---|---|
| `grammar.js` | 文法 |
| `src/scanner.c` | 外部スキャナ（入れ子にできるブロックコメント `/* /* */ */` を読む） |
| `src/parser.c` など | `tree-sitter generate` が grammar.js から作るもの（手で書き換えない） |
| `queries/highlights.scm` | 色付け（キャプチャの名前は nvim-treesitter の決まり） |
| `queries/locals.scm` | 名前の有効範囲 |
| `queries/folds.scm` / `queries/indents.scm` | 折りたたみと字下げ |
| `test/corpus/` | `tree-sitter test` のテスト |

各エディタでの使い方は [editors/README.md](../README.md) を参照してください。

## 文法を変えるとき

Node.js と npm が要ります（kirsch 本体のビルドには要りません）。

```sh
cd editors/tree-sitter-kirsch
npm ci
npx tree-sitter generate   # src/ を作り直す（作り直した src/ もコミットする）
npx tree-sitter test       # test/corpus のテスト
npx tree-sitter parse ../../tests/cases/*.kirsch --quiet --stat   # 実際のファイルを読めるか
```

言語の構文を変えたら、この文法・`queries/`・[editors/helix/queries](../helix/queries) と、
VS Code の [TextMate 文法](../vscode/syntaxes/kirsch.tmLanguage.json) もそろえてください。
CI は、コミットした `src/` が grammar.js から作り直したものと同じかを確かめます。
