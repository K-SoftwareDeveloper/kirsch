# kirsch for VS Code

[kirsch](https://github.com/K-SoftwareDeveloper/kirsch) 言語を VS Code で書くための拡張です。

- `.kirsch` ファイルに色を付けます
- 書き間違いに波線を出します（保存しなくても、打つたびに調べます）
- 「ドキュメントのフォーマット」で `kirsch fmt` と同じ形に整えます
- 名前にマウスを乗せると、型や宣言の形を見せます
- 定義へ移動（F12）、参照の一覧（Shift+F12）、同じ名前のハイライトができます
- 名前の変更（F2）で、変数・関数・型などの名前を、使っているところごとまとめて変えます
  （`kirsch.toml` のあるプロジェクトでは、モジュールをまたいで変えます）
- 補完: `.` の後ろでメンバを、それ以外ではその位置で使える名前とキーワードを出します
- アウトライン（ドキュメントシンボル）に関数・struct・enum とそのメンバを出します

## 使う前に

この拡張は `kirsch lsp` を起動して動きます。先に kirsch をインストールして、
ターミナルで `kirsch --version` が動くことを確かめてください。

`kirsch` が `PATH` にないときは、ユーザー設定の **kirsch.path** にコマンドの場所を書きます
（開いたフォルダの `.vscode/settings.json` では変えられません。他人のリポジトリが、起動する
コマンドを差し替えられないようにするためです）。

```json
{
  "kirsch.path": "/home/you/.local/bin/kirsch"
}
```

## 信頼していないフォルダ

VS Code の制限モード（信頼していないフォルダ）では、色付けだけが使えます。言語サーバーは、
プロジェクトの kirsch.toml に書かれた git の依存を取得するので、フォルダを信頼したときに起動します。

## 設定

| 設定 | 意味 |
|---|---|
| `kirsch.path` | `kirsch` コマンドの場所。空なら `PATH` から探す（ユーザー設定にだけ書ける） |
| `kirsch.trace.server` | `kirsch lsp` とのやりとりを出力パネルに記録する（`off` / `messages` / `verbose`） |

## コマンド

- **kirsch: 言語サーバーを再起動する** — 動きがおかしいときや、kirsch を入れ直したときに使います。

## ほかのエディタ

`kirsch lsp` は Neovim・Helix・Emacs などでも使えます。[editors/README.md](../README.md) を参照してください。

## ビルドのしかた

Node.js と npm が要ります。

```sh
cd editors/vscode
npm ci
npm run package   # kirsch.vsix ができる
code --install-extension kirsch.vsix
```
