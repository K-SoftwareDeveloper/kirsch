# kirsch

C++ の良いところを残し、悪いところを解消することを目指すプログラミング言語。kirsch のソースは C++23 に変換してからネイティブコンパイルする。

> v0.3。値型・参照型（参照カウント）・enum とパターンマッチ・`Result` によるエラー処理・ジェネリクス・ラムダ・モジュールとパッケージ・標準ライブラリ・テスト・フォーマッタ・LSP に加えて、C++ ライブラリの呼び出し（vcpkg）、並行・並列処理、C のライブラリの取り込み（`kirsch bindgen`）、ゲーム開発向けの同梱ライブラリ（GLFW・Vulkan）が使える。

```cpp
import std.math;

enum Shape {
    Circle(f64 radius),
    Rect(f64 w, f64 h),
};

f64 area(Shape s) => match (s) {
    Circle(r) => math.pi() * r * r,
    Rect(w, h) => w * h,
};

void main() {
    List<Shape> shapes = [Shape.Circle(1.0), Shape.Rect(2.0, 3.0)];
    for (auto s in shapes) {
        println("{area(s):.2}");
    }
}
```

## インストール

Linux・macOS（Homebrew）・Windows（MSYS2 の UCRT64 のシェル）で、kirsch と、kirsch に要るもの（C++ コンパイラ・CMake・Ninja・git・vcpkg など）をまとめて入れられる。

```sh
curl -fsSL https://raw.githubusercontent.com/K-SoftwareDeveloper/kirsch/main/install.sh | sh
```

新しい版が出たら `kirsch update`（要る道具も必要なら新しくする。`--check` で調べるだけ）。詳しくは[入門ガイド](docs/guide/getting-started.md)の 1 節。

## 使い方

```sh
kirsch new myapp          # プロジェクトを作る
cd myapp
kirsch run                # ビルドして実行する（target/debug/myapp）
kirsch build --release    # 最適化してビルドする（target/release/myapp）
kirsch test               # テストを走らせる
kirsch fmt                # 整形する
kirsch add --cpp fmt      # vcpkg の C/C++ ライブラリを依存に加える
kirsch bindgen glfw3.h --prefix glfw -o src/glfw.kirsch   # C のヘッダから宣言を生成する
kirsch lsp                # 言語サーバー（エディタが起動する）
kirsch update             # kirsch を最新のリリースに更新する

kirsch run hello.kirsch       # ファイル 1 つでもビルド・実行できる
```

C++ コンパイラ（環境変数 `CXX`、なければ PATH の `clang++` → `g++` → `c++`）で、生成した C++ をコンパイルする。プロジェクトのビルドには CMake と Ninja を使う。

エラーなどのメッセージは既定で英語。日本語にするには、kirsch.toml の `[package]` に `lang = "ja"` と書くか、環境変数 `KIRSCH_LANG=ja` を設定する（環境変数が優先）。

## ドキュメント

- [公式サイト](https://k-softwaredeveloper.github.io/kirsch/)
- [入門ガイド](docs/guide/getting-started.md)
- [言語リファレンス](docs/reference.md)
- [デバッガで調べる](docs/debugging.md)
- [エディタ（VS Code・Neovim・Helix・Emacs）](editors/README.md)
- [サンプル: 窓と Vulkan の三角形](examples/gfx/)
- [言語仕様](docs/spec.md)
- [技術スタック](docs/tech-stack.md)
- [実装タスク](docs/tasks.md)
- [変更履歴](CHANGELOG.md)

## 開発環境

必要なもの: Clang 19 以上または GCC 14 以上、CMake、Ninja、git、vcpkg（詳細は [技術スタック](docs/tech-stack.md)）。

macOS は Xcode 16.3 以上の Apple Clang でもよい。Windows は MSYS2 の UCRT64 のシェルで、Clang（既定。`CXX=clang++`）か GCC でビルドする（MSVC には対応しない。vcpkg の triplet は CMakeLists.txt が、Clang なら `x64-mingw-clang-static`（triplets/。ライブラリも Clang でビルドする）、GCC なら `x64-mingw-static` にする。vcpkg の準備は `bootstrap-vcpkg.bat`）。OS ごとの方針は [技術スタック §6](docs/tech-stack.md#6-対象プラットフォーム)。

あるとよいもの: libclang のヘッダ（`kirsch bindgen`。Ubuntu: `libclang-19-dev`、Arch: `clang`）、pkg-config と GLFW（同梱の gfx ライブラリのテスト。Ubuntu: `pkg-config libglfw3-dev`、Arch: `pkgconf glfw`）、Vulkan のドライバ（gfx のテストで描画する。画面のない環境では mesa の lavapipe）。なければ、それを使うテストは登録しない。

vcpkg は manifest モードで使う。未導入なら次のように入れて、`VCPKG_ROOT` を設定する（場所は任意）。

```sh
git clone https://github.com/microsoft/vcpkg.git ~/.local/share/vcpkg
~/.local/share/vcpkg/bootstrap-vcpkg.sh -disableMetrics

# ~/.bashrc などに追加
export VCPKG_ROOT="$HOME/.local/share/vcpkg"
export PATH="$VCPKG_ROOT:$PATH"
```

### ビルド

`CMakePresets.json` に `debug` / `release` / `asan`（Debug + AddressSanitizer / UndefinedBehaviorSanitizer）/ `tsan`（Debug + ThreadSanitizer。スレッドを使うテストを、生成コードも ThreadSanitizer 付きで走らせる）の4つのプリセットがある。初回の configure で `vcpkg.json` の依存ライブラリが自動で取得される。

```sh
cmake --preset debug          # build/debug に configure
cmake --build --preset debug
ctest --preset debug
```

コンパイラを指定するときは `CXX=clang++ cmake --preset debug` のようにする。

ビルドした kirsch は `build/debug/compiler/kirsch` にある。開発中はソースツリーの `runtime/include` をランタイムとして使う。

### CI

GitHub Actions（[`.github/workflows/ci.yml`](.github/workflows/ci.yml)）で、push（`main`）と PR のたびに次の7通りでビルド・テストする。どれも警告をエラーとして扱う（`KIRSCH_WARNINGS_AS_ERRORS=ON`）。

| OS | コンパイラ | プリセット |
|---|---|---|
| Linux | GCC 14 / Clang 19（対応する最低バージョン） | `debug` / `asan` |
| Linux | Clang 19 | `tsan` |
| macOS | Apple Clang（Xcode） | `debug` |
| Windows | MSYS2 の UCRT64 の Clang（kirsch のコマンドのテストは GCC でも） | `debug` |

## ライセンス

以下のどちらかを選んで利用できます（デュアルライセンス）。

- Apache License, Version 2.0（[LICENSE-APACHE](LICENSE-APACHE)）
- MIT License（[LICENSE-MIT](LICENSE-MIT)）

### コントリビューション

明示的な意思表示がない限り、あなたがこのプロジェクトに意図的に提出したコントリビューションは、Apache-2.0 ライセンスの定義に従い、追加の条件なしで上記のデュアルライセンスの下で提供されるものとします。

## セキュリティ

脆弱性は公開の Issue ではなく、GitHub の非公開の報告で知らせてください（[SECURITY.md](SECURITY.md)）。
