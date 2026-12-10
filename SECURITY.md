# セキュリティ

## 脆弱性の報告

kirsch（コンパイラ・ツール・ランタイム・同梱ライブラリ・VS Code 拡張・install.sh）の脆弱性を
見つけたら、公開の Issue には書かず、GitHub の非公開の報告を使ってください。

1. リポジトリの **Security** タブを開く
2. **Report a vulnerability** を押す
3. 再現の手順、影響、使った kirsch の版（`kirsch --version`）を書く

受け取ったら、なるべく早く返事をします。直したら、修正した版と一緒に公開します。

## 対応する版

直すのは最新のリリースだけです（`kirsch update` で更新できます）。

## kirsch を安全に使うために

- **他人のプロジェクトをビルドするとき**: `kirsch build` は kirsch.toml の依存（git の
  パッケージ・vcpkg のライブラリ）を取得してビルドします。vcpkg のライブラリのビルドでは
  vcpkg のスクリプトが動きます。`kirsch run` と `kirsch test` はプログラムを実行します。
  信頼できないプロジェクトは、ビルドする前に kirsch.toml と src/ を確かめてください。
- **`unsafe` と `extern cpp`**: `unsafe` の中のコードと、`import cpp` で取り込んだ C++ の
  コードは、kirsch の安全の保証の外にあります。
- **install.sh**: `curl … | sh` で実行する前に、スクリプトを読んで確かめることができます
  （<https://github.com/K-SoftwareDeveloper/kirsch/blob/main/install.sh>）。パッケージを入れる
  前には、何を入れるかを表示して確かめます。
- **VS Code 拡張**: 信頼していないフォルダ（制限モード）では、言語サーバーを起動しません。
  `kirsch.path` はユーザー設定にだけ書けます。

## kirsch が守っていること

- kirsch.toml・kirsch.lock の値は、git のオプションとして読まれないように確かめてから使い、
  git の転送のしかたは https・http・ssh・git・file に絞ります。
- vcpkg・pkg-config のライブラリの名前と版は、決まった文字だけを受け付けます（生成する
  CMake とパスに入るため）。
- 範囲外の添字と、整数のオーバーフロー（デバッグビルド）は、未定義動作ではなく
  panic で止まります。
