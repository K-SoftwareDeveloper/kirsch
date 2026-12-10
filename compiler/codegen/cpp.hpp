#pragma once

// C++ 生成（docs/spec.md §2, §14、docs/tech-stack.md §2.3）。
//
// KIR の Module から、1 つの C++23 のソースファイル（の文字列）を作る。生成したコードは
// ランタイム（runtime/include/kirsch/runtime.hpp）だけをインクルードし、例外なしで
// （-fno-exceptions で）コンパイルできる。
//
// ## 生成するコードの形
//
//   // （ヘッダのコメント）
//   #include <kirsch/runtime.hpp>
//
//   namespace ks {
//   std::int32_t f_fib(std::int32_t v0_n);     // 先にすべての関数を宣言する（相互再帰のため）
//
//   #line 1 "fib.kirsch"
//   std::int32_t f_fib([[maybe_unused]] const std::int32_t v0_n) {
//   #line 2 "fib.kirsch"
//       if (v0_n < std::int32_t{2}) {
//       ...
//   }
//   } // namespace ks
//
//   int main() {                               // kirsch の main を呼ぶ（CppOptions::entry_point）
//       ks::f_main();
//       return 0;
//   }
//
// ## 名前
//
// kirsch の名前は C++ のキーワード（`new`, `template` など）や標準ライブラリの名前とぶつかり
// うるので、そのまま使わない。
//
//   関数         f_<名前>（名前空間 ks の中）
//   引数・変数   v<通し番号>_<名前>
//
// 変数の通し番号は kir::Local::index()。同じ関数の中の同じ名前の変数を区別する。
//
// ## 式
//
//   - 整数の算術・シフト・ビット演算・++ / -- は、ランタイムの関数（kirsch/int.hpp）で行う。
//     オーバーフローの検出と、型を保つ（i8 + i8 を int にしない）ため。比較と論理演算は
//     C++ の演算子をそのまま使う。
//   - kirsch では式を左から右に評価する。C++ では二項演算子の両辺や関数の引数を評価する順番が
//     決まっていないので、順番で結果が変わりうるとき（両辺に関数呼び出しがある、片方が
//     変数を書き換えてもう片方が読む、など）だけ、その場で呼ぶラムダの中で 1 つずつ一時変数に
//     入れてから計算する。順番で変わるかの判断は cpp.cpp の Effects を参照。
//   - 整数リテラルは型を明示する（`std::int8_t{-128}`）。
//
// ## #line
//
// 文と関数の前に `#line <行> "<.kirsch のパス>"` を出す。gdb / lldb で .kirsch の行が表示され、
// ランタイムの panic のメッセージにも .kirsch の位置が出る（kirsch/panic.hpp）。

#include "kir/kir.hpp"
#include "source/source_manager.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace kirsch::codegen {

struct CppOptions {
    // 文と関数の前に `#line` を出すか。
    bool line_directives = true;

    // C++ の `int main()` を出して、kirsch の main を呼ぶか。true のときは、Module に
    // `void main()` か `i32 main()`（引数なし）があること（そうでなければ kirsch のバグとして
    // 異常終了する。入口の検査はドライバで行う）。i32 の戻り値は終了コードになる。
    bool entry_point = true;

    // entry_point の代わりに、テストを走らせる `int main` を出す（`kirsch test`）。テストは
    // `void test_名前()`（引数なし、ジェネリックでない、トップレベルの関数）。
    //
    //   <実行ファイル> --list         テストの名前を 1 行に 1 つ書く
    //   <実行ファイル> --run <名前>   そのテストを走らせる（失敗すれば panic で止まる）
    //
    // 名前は、入口のモジュールなら `test_a`、ほかのモジュールなら `geometry.vec.test_a`。
    bool test_entry_point = false;
    // テストを探すモジュール（Module::modules() の添字）。空ならすべて。
    std::vector<std::uint32_t> test_modules;
};

// module を C++ のソースにする。sources は module の span() が指すファイルを持っていること
// （`#line` の行番号とパスに使う）。
[[nodiscard]] std::string generate_cpp(const kir::Module& module,
                                       const source::SourceManager& sources,
                                       const CppOptions& options = {});

// C++ の関数（`extern cpp`）を呼ぶラッパーのファイルの名前の終わり（`main.bridge.cpp`）。
// このファイルだけは例外を有効にしてコンパイルする（docs/spec.md §9.2）。
inline constexpr std::string_view kBridgeSuffix = ".bridge.cpp";

// generate_cpp() と同じ module の、C++ の関数を呼ぶラッパーのファイル（例外を有効にして
// generate_cpp() のファイルとは別にコンパイルする）。C++ の関数がなければ空文字列。
[[nodiscard]] std::string generate_cpp_bridge(const kir::Module& module,
                                              const source::SourceManager& sources,
                                              const CppOptions& options = {});

// 生成した C++ のファイル 1 つ。
struct CppFile {
    // 出力先のディレクトリからの相対パス（`main.cpp`, `geometry/vec.hpp` など）。
    std::string path;
    std::string content;
    // 例外を有効にしてコンパイルする .cpp なら true（C++ の関数を呼ぶラッパーと、C++ のヘッダを
    // （import したモジュールを通してでも）インクルードするモジュール。docs/spec.md §9.2）。
    bool exceptions = false;
};

// module のモジュール m の C++ が、C++ のヘッダ（`import cpp`）を import したモジュールを通して
// でもインクルードするなら true。C++ のヘッダは例外を使うことがあるので、そのモジュールの C++ は
// 例外を有効にしてコンパイルする（kirsch のコード自体は例外を使わない）。
[[nodiscard]] bool includes_cpp_headers(const kir::Module& module, std::uint32_t m);

// module を、kirsch のモジュール（.kirsch のファイル）ごとの .hpp / .cpp にする（docs/spec.md
// §10）。 入口のモジュールは `main.hpp` / `main.cpp`、`import a.b` で読み込むモジュールは `a/b.hpp`
// / `a/b.cpp`。
//
//   .hpp  import したモジュールの .hpp のインクルード、struct と関数の宣言、struct と enum の
//         定義、テンプレート（ジェネリックな関数・型）の定義
//   .cpp  自分の .hpp のインクルードと、テンプレートでない関数・メソッドの定義。入口の
//         モジュールの .cpp には `int main()` もある（CppOptions::entry_point）
//
// 1 つのモジュールを変えても、それを import していないモジュールの .cpp はコンパイルし直さずに
// 済む（インクリメンタルビルド）。
[[nodiscard]] std::vector<CppFile> generate_cpp_files(const kir::Module& module,
                                                      const source::SourceManager& sources,
                                                      const CppOptions& options = {});

} // namespace kirsch::codegen
