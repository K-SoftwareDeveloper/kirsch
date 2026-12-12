# kirx for VS Code

[kirx](https://github.com/K-SoftwareDeveloper/kirsch) 言語を VS Code で書くための拡張です。

- `.kirx` ファイルに色を付けます
- 書き間違いに波線を出します（保存しなくても、打つたびに調べます）
- 「ドキュメントのフォーマット」で `kirx fmt` と同じ形に整えます
- 名前にマウスを乗せると、型や宣言の形を見せます
- 定義へ移動（F12）、参照の一覧（Shift+F12）、同じ名前のハイライトができます
- 名前の変更（F2）で、変数・関数・型などの名前を、使っているところごとまとめて変えます
  （`kirx.toml` のあるプロジェクトでは、モジュールをまたいで変えます）
- 補完: `.` の後ろでメンバを、それ以外ではその位置で使える名前とキーワードを出します
- アウトライン（ドキュメントシンボル）に関数・struct・enum とそのメンバを出します

## 使う前に

この拡張は `kirx lsp` を起動して動きます。先に kirx をインストールして、
ターミナルで `kirx --version` が動くことを確かめてください。

`kirx` が `PATH` にないときは、ユーザー設定の **kirx.path** にコマンドの場所を書きます
（開いたフォルダの `.vscode/settings.json` では変えられません。他人のリポジトリが、起動する
コマンドを差し替えられないようにするためです）。

```json
{
  "kirx.path": "/home/you/.local/bin/kirx"
}
```

## 信頼していないフォルダ

VS Code の制限モード（信頼していないフォルダ）では、色付けだけが使えます。言語サーバーは、
プロジェクトの kirx.toml に書かれた git の依存を取得するので、フォルダを信頼したときに起動します。

## 設定

| 設定 | 意味 |
|---|---|
| `kirx.path` | `kirx` コマンドの場所。空なら `PATH` から探す（ユーザー設定にだけ書ける） |
| `kirx.trace.server` | `kirx lsp` とのやりとりを出力パネルに記録する（`off` / `messages` / `verbose`） |

## コマンド

- **kirx: 言語サーバーを再起動する** — 動きがおかしいときや、kirx を入れ直したときに使います。

## ほかのエディタ

`kirx lsp` は Neovim・Helix・Emacs などでも使えます。[editors/README.md](../README.md) を参照してください。

## ビルドのしかた

Node.js と npm が要ります。

```sh
cd editors/vscode
npm ci
npm run package   # kirx.vsix ができる
code --install-extension kirx.vsix
```
