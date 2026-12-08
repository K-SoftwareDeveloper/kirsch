# kirsch

C++ の良いところを残し、悪いところを解消することを目指すプログラミング言語。kirsch のソースは C++23 に変換してからネイティブコンパイルする。

> 現在は開発の初期段階（M1: 関数・整数・制御構文・`println` だけが使える）。

## 使い方

```sh
kirsch run hello.ks            # ビルドして実行する
kirsch build hello.ks          # 実行ファイル ./hello を作る（-o で出力先を指定）
kirsch build --release a.ks    # 最適化する（整数のオーバーフローは panic せずラップアラウンド）
kirsch build --emit-cpp a.cpp a.ks  # 生成した C++ も書き出す
```

```
void main() {
    println("Hello, kirsch!");
}
```

C++ コンパイラ（環境変数 `CXX`、なければ PATH の `clang++` → `g++` → `c++`）で、生成した C++ をコンパイルする。

## ドキュメント

- [言語仕様](docs/spec.md)
- [技術スタック](docs/tech-stack.md)
- [実装タスク](docs/tasks.md)

## 開発環境

必要なもの: Clang 19 以上または GCC 14 以上、CMake、Ninja、git、vcpkg（詳細は [技術スタック](docs/tech-stack.md)）。

vcpkg は manifest モードで使う。未導入なら次のように入れて、`VCPKG_ROOT` を設定する（場所は任意）。

```sh
git clone https://github.com/microsoft/vcpkg.git ~/.local/share/vcpkg
~/.local/share/vcpkg/bootstrap-vcpkg.sh -disableMetrics

# ~/.bashrc などに追加
export VCPKG_ROOT="$HOME/.local/share/vcpkg"
export PATH="$VCPKG_ROOT:$PATH"
```

### ビルド

`CMakePresets.json` に `debug` / `release` / `asan`（Debug + AddressSanitizer / UndefinedBehaviorSanitizer）の3つのプリセットがある。初回の configure で `vcpkg.json` の依存ライブラリが自動で取得される。

```sh
cmake --preset debug          # build/debug に configure
cmake --build --preset debug
ctest --preset debug
```

コンパイラを指定するときは `CXX=clang++ cmake --preset debug` のようにする。

ビルドした kirsch は `build/debug/compiler/kirsch` にある。開発中はソースツリーの `runtime/include` をランタイムとして使う。

### CI

GitHub Actions（[`.github/workflows/ci.yml`](.github/workflows/ci.yml)）で、push（`main`）と PR のたびに次の4通りでビルド・テストする。どれも警告をエラーとして扱う（`KIRSCH_WARNINGS_AS_ERRORS=ON`）。

| コンパイラ | プリセット |
|---|---|
| GCC 14 / Clang 19（対応する最低バージョン） | `debug` / `asan` |

## ライセンス

以下のどちらかを選んで利用できます（デュアルライセンス）。

- Apache License, Version 2.0（[LICENSE-APACHE](LICENSE-APACHE)）
- MIT License（[LICENSE-MIT](LICENSE-MIT)）

### コントリビューション

明示的な意思表示がない限り、あなたがこのプロジェクトに意図的に提出したコントリビューションは、Apache-2.0 ライセンスの定義に従い、追加の条件なしで上記のデュアルライセンスの下で提供されるものとします。
