# kirsch

C++ の良いところを残し、悪いところを解消することを目指すプログラミング言語。kirsch のソースは C++23 に変換してからネイティブコンパイルする。

> v0.1（最初の公開版）。値型・参照型（参照カウント）・enum とパターンマッチ・`Result` によるエラー処理・ジェネリクス・ラムダ・モジュールとパッケージ・標準ライブラリ・テスト・フォーマッタが使える。C++ ライブラリの呼び出し（M8）、並列処理（M9）、ゲーム開発向けの同梱ライブラリ（GLFW・Vulkan。M12）は v0.1 の後に入る。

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

## 使い方

```sh
kirsch new myapp          # プロジェクトを作る
cd myapp
kirsch run                # ビルドして実行する（target/debug/myapp）
kirsch build --release    # 最適化してビルドする（target/release/myapp）
kirsch test               # テストを走らせる
kirsch fmt                # 整形する
kirsch add --cpp fmt      # vcpkg の C/C++ ライブラリを依存に加える（次のバージョンから）
kirsch bindgen glfw3.h --prefix glfw -o src/glfw.ks   # C のヘッダから宣言を生成する（次のバージョンから）
kirsch lsp                # 言語サーバー（エディタが起動する）

kirsch run hello.ks       # ファイル 1 つでもビルド・実行できる
```

C++ コンパイラ（環境変数 `CXX`、なければ PATH の `clang++` → `g++` → `c++`）で、生成した C++ をコンパイルする。プロジェクトのビルドには CMake と Ninja を使う。

## ドキュメント

- [入門ガイド](docs/guide/getting-started.md)
- [言語リファレンス](docs/reference.md)
- [デバッガで調べる](docs/debugging.md)
- [VS Code 拡張](editors/vscode/README.md)
- [サンプル: 窓と Vulkan の三角形](examples/gfx/)
- [言語仕様](docs/spec.md)
- [技術スタック](docs/tech-stack.md)
- [実装タスク](docs/tasks.md)
- [変更履歴](CHANGELOG.md)

## 開発環境

必要なもの: Clang 19 以上または GCC 14 以上、CMake、Ninja、git、vcpkg（詳細は [技術スタック](docs/tech-stack.md)）。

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

GitHub Actions（[`.github/workflows/ci.yml`](.github/workflows/ci.yml)）で、push（`main`）と PR のたびに次の5通りでビルド・テストする。どれも警告をエラーとして扱う（`KIRSCH_WARNINGS_AS_ERRORS=ON`）。

| コンパイラ | プリセット |
|---|---|
| GCC 14 / Clang 19（対応する最低バージョン） | `debug` / `asan` |
| Clang 19 | `tsan` |

## ライセンス

以下のどちらかを選んで利用できます（デュアルライセンス）。

- Apache License, Version 2.0（[LICENSE-APACHE](LICENSE-APACHE)）
- MIT License（[LICENSE-MIT](LICENSE-MIT)）

### コントリビューション

明示的な意思表示がない限り、あなたがこのプロジェクトに意図的に提出したコントリビューションは、Apache-2.0 ライセンスの定義に従い、追加の条件なしで上記のデュアルライセンスの下で提供されるものとします。
