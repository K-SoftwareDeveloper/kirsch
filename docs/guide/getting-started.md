# kirsch 入門ガイド

kirsch は、C++ の速さと表現力を残しつつ、C++ の面倒なところ（ヘッダファイル、手動のメモリ管理、ムーブとコピーの使い分け、長いテンプレートのエラー、CMake の設定）をなくすことを目指した言語です。kirsch のソースは C++23 に変換してからネイティブコンパイルします。

このガイドでは、kirsch を入れて、プログラムを書き、プロジェクトに分けて、テストするまでを順に説明します。言語の細かい規則は [言語リファレンス](../reference.md) と [言語仕様](../spec.md) にあります。

> v0.2 から、C++ ライブラリの呼び出し、並列処理、窓を開いて Vulkan で描くための同梱ライブラリも使えます。

## 1. インストール

Linux・macOS・Windows で動きます。次の 1 行で kirsch と、kirsch に要るものがすべて入ります。

```sh
curl -fsSL https://raw.githubusercontent.com/K-SoftwareDeveloper/kirsch/main/install.sh | sh
```

- **macOS**: [Homebrew](https://brew.sh) を先に入れておきます。C++ コンパイラは Xcode 16.3 以上の Apple Clang を使います（`xcode-select --install` で入ります。古ければ Homebrew の LLVM を入れます）。
- **Windows**: [MSYS2](https://www.msys2.org) を入れ、スタートメニューの「MSYS2 UCRT64」のシェルで上の 1 行を実行します（`curl` がなければ `pacman -S curl`）。kirsch も MSYS2 のシェルから使います。Visual Studio（MSVC）にはまだ対応していません。

このスクリプト（install.sh）は次のことをします。パッケージを入れる前に、何を入れるかを表示して確かめます。

1. C++23 のコンパイラ（Clang 19 以上か GCC 14 以上。macOS は Apple Clang 17 以上でもよい）、CMake 3.25 以上、Ninja、git、pkg-config などを、パッケージマネージャー（pacman・apt・dnf・zypper、macOS は Homebrew、Windows は MSYS2 の pacman）で入れる。あると便利なもの（窓を開く `gfx` に使う GLFW と Vulkan のドライバ、`kirsch bindgen` に使う libclang）も入れる（`--minimal` を付けると入れない）
2. vcpkg（C/C++ のライブラリの管理）を `~/.kirsch/vcpkg` に入れる（環境変数 `VCPKG_ROOT` があればそちらを使う）
3. kirsch の最新のリリースをソースからビルドして、`~/.local/bin/kirsch` に入れる（`--prefix` で場所を変えられる）
4. `~/.local/bin` が `PATH` にないときなどは、`~/.bashrc` などに設定を足す

終わったら、新しいシェルを開いて確かめます。

```sh
kirsch --version
```

新しい版が出たら、`kirsch update` で更新します。新しい版をビルドして入れ直し、新しい版に要る道具（コンパイラや CMake）が足りなければ入れ、vcpkg も新しくします。`kirsch update --check` なら、更新があるかを調べるだけです。

<details>
<summary>自分でビルドして入れるとき</summary>

必要なもの: Clang 19 以上か GCC 14 以上、CMake 3.25 以上、Ninja、git、vcpkg（README の「開発環境」を見てください）。

```sh
git clone https://github.com/K-SoftwareDeveloper/kirsch.git
cd kirsch
cmake --preset release
cmake --build --preset release
cmake --install build/release --prefix ~/.local
```

`~/.local/bin/kirsch` とランタイム（`~/.local/share/kirsch/runtime/include`）が入ります。`~/.local/bin` を `PATH` に入れておきます。clone したディレクトリで `sh install.sh` を実行しても、そのソースをビルドして入れられます（足りない道具も入れます）。

</details>

C++ コンパイラは環境変数 `CXX` で選べます（なければ `clang++` → `g++` → `c++` の順に探します）。

## 2. はじめてのプログラム

`hello.kirsch` を作ります。

```cpp
void main() {
    println("Hello, kirsch!");
}
```

```sh
kirsch run hello.kirsch        # ビルドして実行する
kirsch build hello.kirsch      # 実行ファイル ./hello を作る
```

（Windows では、実行ファイルは `hello.exe` になります。）

kirsch の見た目は C++ に近く、文は `;` で終わります。`main` は `void main()` か、終了コードを返す `int main()` です。

エラーなどのメッセージは、既定では英語で出ます。日本語にするには、環境変数 `KIRSCH_LANG=ja` を設定するか（`export KIRSCH_LANG=ja` をシェルの設定に書いておくと楽です）、プロジェクト（§10）の `kirsch.toml` に `lang = "ja"` と書きます。

## 3. 値と型

```cpp
void main() {
    int count = 3;              // int は i32
    i64 big = 10000000000;
    f64 ratio = 0.75;
    bool ok = true;
    char c = 'あ';
    string name = "kirsch";
    auto list = [1, 2, 3];      // List<int>（型は推論できる）

    println("{name} は {count} 歳");      // 文字列補間
    println("{ratio:.1}");                // 書式指定 → 0.8
}
```

- 数の型を暗黙に変換することはありません。`i64 b = count;` はエラーで、`i64(count)` と書きます。
- 整数のオーバーフローは、デバッグビルドでは panic（プログラムを止める）、`--release` ではラップアラウンドします。
- `const` を付けた変数は書き換えられません。

## 4. 関数

```cpp
int add(int a, int b) {
    return a + b;
}

int square(int x) => x * x;      // 本体が式 1 つなら => で書ける

void connect(string host, int port = 80, bool tls = false) {
    println("{host}:{port} tls={tls}");
}

void main() {
    println(add(1, square(3)));         // 10
    connect("example.com", tls: true);  // 名前付き引数
}
```

引数は読み取り専用です。呼び出し元の変数を書き換えてほしいときは `ref` を付け、呼び出す側にも `ref` と書きます。

```cpp
void push_twice(ref List<int> xs, int v) {
    xs.push(v);
    xs.push(v);
}

void main() {
    List<int> nums = [];
    push_twice(ref nums, 3);
    println(nums.len);   // 2
}
```

## 5. struct と class

kirsch の型は **値型** と **参照型** に分かれます。

`struct` は値型です。代入すると独立したコピーになります（中身が大きいものは書き換えるまで共有するので、コピーは安い）。

```cpp
struct Vec2 {
    f64 x = 0.0;
    f64 y = 0.0;

    f64 length() const => math.sqrt(x * x + y * y);
    Vec2 operator+(Vec2 o) const => Vec2{x + o.x, y + o.y};
};

Vec2 a = Vec2{3.0, 4.0};
Vec2 b = a;        // b は独立した値
b.x = 10.0;        // a.x は 3.0 のまま
```

`class` は参照型です。代入すると同じオブジェクトを共有し、最後の参照がなくなった瞬間にデストラクタが走ってメモリが解放されます（参照カウント）。`new` も `delete` もありません。

```cpp
class Account {
    string owner;
    i64 balance = 0;

    public Account(string owner) { this.owner = owner; }
    public void deposit(i64 amount) { balance += amount; }
    public i64 get_balance() const => balance;
};

void main() {
    Account a = Account("kado");
    Account b = a;             // 同じオブジェクト
    b.deposit(100);
    println(a.get_balance());  // 100
}
```

- class のメンバは何も書かなければ `private` です。
- 自分を書き換えないメソッドには `const` を付けます。
- 継承は `class LoudGreeter : Greeter`、動的ディスパッチには `virtual` / `override` を書きます。
- class が互いを指すと（循環参照）解放されません。片方を `weak T?` にします。デバッグビルドでは、解放されずに残ったオブジェクトがあると終了時に警告が出ます。

## 6. null 安全と enum

変数は null になりません。null を許すときは `T?` と書きます。

```cpp
string? nickname = null;
println(nickname ?? "名無し");      // null なら右の値
if (string n = nickname) {          // null でなければ取り出す
    println(n);
}
```

`enum` は値を持てる直和型で、`match` で場合分けします。すべての場合を書いていないとコンパイルエラーになります。

```cpp
enum Shape {
    Circle(f64 radius),
    Rect(f64 w, f64 h),
};

f64 area(Shape s) => match (s) {
    Circle(r) => math.pi() * r * r,
    Rect(w, h) => w * h,
};
```

## 7. エラー処理

kirsch に例外はありません。失敗しうる関数は `Result<T, E>` を返し、`?` で呼び出し元に伝えます。

```cpp
Result<int, string> parse_age(string text) {
    if (int v = text.parse_int()) {
        return Ok(v);
    }
    return Err("数ではない: {text}");
}

Result<int, string> next_age(string text) {
    int age = parse_age(text)?;     // Err ならここで return する
    return Ok(age + 1);
}

void main() {
    match (next_age("41")) {
        Ok(n) => println("next: {n}"),
        Err(e) => println("error: {e}"),
    }
}
```

回復できない誤り（リストの範囲外、`unwrap()` の失敗など）は `panic` になり、メッセージと `.kirsch` の行を表示してプログラムが止まります。

## 8. コレクションとラムダ

```cpp
List<int> nums = [3, 1, 4, 1, 5];
auto doubled = nums.map((x) => x * 2);
auto big = doubled.filter((x) => x > 4);
auto sorted = nums.sort();

int total = 0;
nums.for_each([ref total](int x) { total += x; });   // 外の変数を書き換えるときは [ref x]

Map<string, int> counts = [];
for (auto w in "a b a".split(" ")) {
    counts[w] = (counts.get(w) ?? 0) + 1;
}

for (auto i in 0..3) { print(i); }   // 012
```

## 9. 標準ライブラリ

文字列のメソッドは import なしで使えます。数学関数・ファイル入出力は import します。

```cpp
import std.math;
import std.io;

void main() {
    println("  hi  ".trim().to_upper());          // HI
    println(math.sqrt(2.0));

    match (io.read_file("notes.txt")) {
        Ok(text) => println(text.lines().len),
        Err(e) => io.eprintln(e),
    }
}
```

一覧は [言語仕様 §12](../spec.md#12-標準ライブラリ初期スコープ) にあります。

## 10. プロジェクト

ファイルが増えたらプロジェクトにします。

```sh
kirsch new myapp
cd myapp
kirsch run
```

```
myapp/
  kirsch.toml      パッケージの名前と依存
  src/
    main.kirsch        入口
```

1 つのファイルが 1 つのモジュールです。`src/geometry/vec.kirsch` は `geometry.vec` というモジュールになり、ほかのファイルから import できます。ほかのモジュールから使えるのは `public` を付けたものだけです。ヘッダファイルはありません。

```cpp
// src/geometry/vec.kirsch
public struct Vec2 {
    f64 x;
    f64 y;
};

public f64 dot(Vec2 a, Vec2 b) => a.x * b.x + a.y * b.y;
```

```cpp
// src/main.kirsch
import geometry.vec;

void main() {
    vec.Vec2 v = vec.Vec2{1.0, 2.0};
    println(vec.dot(v, v));
}
```

`kirsch build` は変わったモジュールだけをコンパイルし直します。実行ファイルは `target/debug/myapp`（`--release` なら `target/release/myapp`）にできます。

メッセージを日本語にするなら、`kirsch.toml` の `[package]` に `lang = "ja"` と書きます（書かなければ英語）。

```toml
[package]
name = "myapp"
version = "0.1.0"
lang = "ja"
```

ほかの kirsch のパッケージは `kirsch.toml` に書いて使います。

```toml
[dependencies]
mathlib = { path = "../mathlib" }
utils = { git = "https://github.com/example/utils.git", tag = "v1.0.0" }
```

## 11. テスト

`void test_名前()` の関数がテストになります。`import std.test;` で `assert` などが使えます。

```cpp
// src/calc.kirsch
import std.test;

public int add(int a, int b) => a + b;

void test_add() {
    test.assert_eq(add(1, 2), 3);
    test.assert(add(-1, 1) == 0);
}
```

```sh
kirsch test             # src/ のすべてのテスト
kirsch test add         # 名前に add を含むテストだけ
kirsch test calc.kirsch     # ファイル 1 つのテスト
```

テストは 1 つずつ別のプロセスで走るので、panic したテストだけが失敗になります。

## 12. 整形とデバッグ

```sh
kirsch fmt              # src/ の .kirsch ファイルを整形する
kirsch fmt --check      # 整形されていなければ失敗する（CI 向け）
```

デバッグビルドの実行ファイルは gdb / lldb で `.kirsch` の行のまま調べられます。詳しくは [デバッガで kirsch のプログラムを調べる](../debugging.md) を見てください。

## 13. エディタ

VS Code の kirsch 拡張を入れると、色付け、書き間違いの波線（保存しなくても出る）、整形、名前にマウスを乗せたときの型の表示が使えます。

```sh
code --install-extension kirsch.vsix   # GitHub のリリースのページからダウンロードしたもの
```

拡張は裏で `kirsch lsp` を起動します。`kirsch` が `PATH` にないときは、VS Code の設定 `kirsch.path` にコマンドの場所を書きます。LSP を使えるほかのエディタでも、言語サーバーのコマンドに `kirsch lsp` を指定すれば同じように使えます。拡張を自分でビルドする方法は [editors/vscode/README.md](../../editors/vscode/README.md) にあります。

## 14. C++ のライブラリを使う

C++ のヘッダを `import cpp` でインクルードし、使う関数と型を `extern cpp` に書くと、kirsch から呼べます。C++ の関数が例外を投げたときは、プログラムを panic で止めます。

```cpp
import cpp "<cmath>";

extern cpp "std" {
    f64 sqrt(f64 x);
}

void main() {
    println(sqrt(2.0));
}
```

vcpkg のライブラリは `kirsch add --cpp` で加えます。初めてのビルドで vcpkg がライブラリを取得してビルドします（`VCPKG_ROOT` がなければ、vcpkg 自体も `~/.kirsch/vcpkg` に取得します）。

```sh
kirsch add --cpp fmt    # kirsch.toml の [cpp.dependencies] に fmt = "<版>" を加える
```

```cpp
import cpp "<fmt/format.h>";

extern cpp "fmt" {
    struct format_int {             // C++ の型は kirsch の値として使える
        format_int(i64 value);
        string str() const;
    }
}

void main() {
    println(format_int(1234567890).str());
}
```

`fmt::format` のようなテンプレートは、`src/` に型を決めた C++ の関数（`.hpp` と `.cpp`）を書いて、それを `extern cpp` で宣言します。`src/` の `.cpp` は kirsch のコードと一緒にコンパイルされます。生ポインタを受け渡す C++ の関数は `unsafe { ... }` の中で呼びます。詳しくは [言語リファレンス](../reference.md) の 19 節を見てください。

## 15. 並列処理

重い計算は `par_map` で CPU のいくつものスレッドに分けられます。使い方は `map` と同じで、結果の順も変わりません。

```cpp
List<int> image = indices.par_map((int i) => mandelbrot(size, i));
```

`--release` でビルドして `map` の版と時間を比べると、速くなったことを確かめられます（例: 12 スレッドの CPU で、1920×1080 の画像を作ってぼかす計算が 0.6 秒から 0.25 秒に。tests/cases/parallel_image.kirsch）。

自分でスレッドを起動するときは `import std.thread;` して `thread.scope` を使います。普通の class のオブジェクトは別のスレッドに渡せません（コンパイルエラーになります）。共有したいオブジェクトは `shared class` にし、書き換えるフィールドは `Mutex<T>` や `Atomic<T>` に入れます。詳しくは [言語リファレンス](../reference.md) の 20 節を見てください。

## 16. 窓を開いて絵を描く

kirsch には、ゲームを作るためのライブラリ `gfx` が付いています。`kirsch.toml` に書かなくても、import すれば使えます。窓は GLFW、描画は Vulkan で、どちらも `unsafe` を書かずに使えます。GLFW は OS のパッケージで入れておきます（Ubuntu なら `sudo apt install libglfw3-dev pkg-config`、Arch なら `sudo pacman -S glfw pkgconf`）。Vulkan のドライバも要ります（GPU のドライバに入っています）。

```cpp
import gfx.glfw;

void main() {
    glfw.Glfw g = glfw.Glfw.init().expect("GLFW を初期化できない");
    glfw.Window w = g.open_window(640, 480, "kirsch の窓").expect("窓を開けない");
    while (!w.should_close()) {
        g.poll_events();
        if (w.is_key_down(glfw.Key.Escape)) {
            w.set_should_close(true);
        }
        w.clear(0.1, 0.1, 0.12);   // 背景を塗る
        w.swap_buffers();          // 描いたものを窓に出す
    }
}
```

窓には OpenGL の文脈ができていて、ループの最後の `swap_buffers` で描いたものが窓に出ます。窓のシステム（X11 か Wayland か）を選ぶときは `glfw.Glfw.init(glfw.InitOptions{platform: glfw.Platform.X11})` のようにします（GLFW 3.4 以上）。Vulkan で描くときは、`glfw.WindowOptions{api: glfw.ClientApi.None}` を `open_window` の 4 つ目の引数に渡して、OpenGL の文脈を作らずに開きます。

Vulkan で三角形を描くサンプルは examples/gfx/triangle/ にあります。そのディレクトリで `kirsch run` すると、色のついた三角形の窓が開きます。シェーダは GLSL で書いて、glslc で SPIR-V にコンパイルしたものを `io.read_bytes` で読み込みます。詳しくは [言語リファレンス](../reference.md) の 19.1 節を見てください。

## 次に読むもの

- [言語リファレンス](../reference.md): 言語の機能の一覧
- [言語仕様](../spec.md): 規則の詳細と設計の理由
