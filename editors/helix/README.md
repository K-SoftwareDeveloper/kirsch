# kirsch for Helix

[Helix](https://helix-editor.com/) で kirsch を書くための設定です。

## 入れ方

1. [languages.toml](languages.toml) の中身を `~/.config/helix/languages.toml` に足します。
   `[[grammar]]` の `rev` は、使っている kirsch の版のタグ（`v0.3.0` など）にしておくと、
   kirsch とパーサーの版がそろいます。
2. tree-sitter のパーサーを取ってきて作ります（C コンパイラが要ります）。

   ```sh
   hx --grammar fetch
   hx --grammar build
   ```

3. 色付けのクエリを Helix の実行時ディレクトリに置きます。

   ```sh
   mkdir -p ~/.config/helix/runtime/queries
   cp -r queries/kirsch ~/.config/helix/runtime/queries/
   ```

4. `hx --health kirsch` で、言語サーバーとパーサーとクエリが見つかることを確かめます。

## 使えるもの

`kirsch lsp` が起動し、書き間違いの表示、ホバー（`space k`）、定義へ移動（`gd`）、参照の一覧
（`gr`）、名前の変更（`space r`）、補完、シンボルの一覧（`space s`）、保存のときの整形が使えます。

## クエリについて

[queries/kirsch](queries/kirsch) は [editors/tree-sitter-kirsch/queries](../tree-sitter-kirsch/queries)
（Neovim の名前の決まり）を、Helix のキャプチャの名前に置き換えたものです。Helix は先に書いた
パターンを優先するので、色付けのパターンの順は Neovim 用と逆になっています。
