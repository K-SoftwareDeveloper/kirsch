#pragma once

// `kirsch bindgen`: C のヘッダから `extern cpp` の宣言の .kirsch を生成する（docs/spec.md §9.4）。
//
//   kirsch bindgen "<GLFW/glfw3.h>" --prefix glfw -o src/glfw.kirsch
//
// ヘッダを libclang で C として読み、名前が --prefix のどれかで始まる（大文字と小文字は区別
// しない）関数・定数（マクロと enum の値）と、それらが使う型（struct / union）を書き出す。
// --allow を書けば、関数はそのファイルに書いた名前（1 行に 1 つ）だけにし、型と enum の値は
// それらの関数から（フィールドを通してでも）使うものだけにする。
//
// ## 型の置き換え
//
//   void / bool / 整数 / 浮動小数   kirsch の同じ大きさの型（char は u8、size_t は usize）
//   enum                           整数（負の値がなければ u32、あれば i32）。値は定数にする
//   T* / const T*                  *T / *const T（void* は *void）
//   関数の引数・戻り値の const char*  string
//   関数ポインタ                   extern fn(...) -> R
//   struct / union                 extern cpp の struct（中身の見えないものはフィールドなし）
//   T[N]（フィールド）              T[N]
//
// 書き出せないもの（可変長引数の関数、ビットフィールド、kirsch の予約語の名前のフィールドなど）は
// 書き出さず、コメントを残す。
//
// ## Vulkan の仕様（--vk-xml）
//
// vk.xml を渡すと、ヘッダにない情報も使って、使いやすい宣言を足す（docs/spec.md §9.5）。
//
//   struct のメンバの決まった値     `u32 sType = VK_STRUCTURE_TYPE_...;`（リテラルで省ける）
//   末尾の省略できる引数            デフォルト引数（ポインタは null、整数は 0）
//   配列の長さ（len）              List を受け取る・返すラッパー関数（`...List`）
//
// libclang は実行時に読み込む（dlopen / LoadLibrary）。環境変数 KIRSCH_LIBCLANG で場所を指定
// できる。なければ libclang.so（macOS は libclang.dylib、Windows は libclang.dll）などの名前で探す。

#include "diag/diagnostic.hpp"

#include <expected>
#include <filesystem>
#include <string>
#include <vector>

namespace kirsch::bindgen {

struct Options {
    // 読むヘッダ（`<GLFW/glfw3.h>` か、ファイルのパス）。
    std::string header;
    // 書き出す名前の始まり（大文字と小文字は区別しない）。空ならすべて。
    std::vector<std::string> prefixes;
    // 書き出す関数の名前（空でなければ、これだけ）。
    std::vector<std::string> allow;
    // libclang に渡すオプション（`-I...`、`-D...`）。
    std::vector<std::string> clang_args;
    // 生成した .kirsch の `import cpp` に書くヘッダ。空なら header。
    std::string import_header;
    // Vulkan の仕様の XML（vk.xml）。空でなければ、その情報も使う。
    std::filesystem::path vk_xml;
};

// ヘッダを読んで、.kirsch の中身を返す。読めなければ（libclang がない、ヘッダの誤りなど）E0021。
[[nodiscard]] std::expected<std::string, diag::Diagnostic> generate(const Options& options);

} // namespace kirsch::bindgen
