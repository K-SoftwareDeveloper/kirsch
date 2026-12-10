#pragma once

// 診断を rustc 風の文字列にする（docs/tech-stack.md §2.3）。
//
//   error[E0301]: 型が一致しない
//    --> main.kirsch:3:13
//     |
//   2 |     i32 a = 10;
//     |     --- ここで i32 と宣言している
//   3 |     i64 b = a;
//     |             ^ i32 の値を i64 の変数に入れられない
//     |
//     = help: i64(a) と書いて明示的に変換する
//
// 下線の位置は端末での見た目の幅で合わせる（タブは空白 4 つに置き換え、全角文字は 2 マス）。

#include "diag/diagnostic.hpp"
#include "source/source_manager.hpp"

#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>

namespace kirsch::diag {

struct RenderOptions {
    // ANSI エスケープシーケンスで色を付けるか。
    bool color = false;
};

// 診断 1 つ分の文字列（最後は改行で終わる）。
// ラベルの範囲は sources に登録されたファイルの中を指していること
// （そうでなければプログラムを異常終了する）。
[[nodiscard]] std::string render(const Diagnostic& diagnostic, const source::SourceManager& sources,
                                 const RenderOptions& options = {});

// stream が色を付けて表示してよい端末か。
// 端末でない（ファイルやパイプ）、環境変数 NO_COLOR が空でない、TERM=dumb のときは false。
[[nodiscard]] bool should_use_color(std::FILE* stream);

// UTF-8 の text を端末に表示したときの幅（マス数）。
// 全角文字・絵文字は 2、結合文字などは 0、タブは 4、制御文字は（置き換えて表示するので）1。
// East Asian Width の厳密な実装ではなく、よく使う範囲だけを見た近似。
[[nodiscard]] std::uint32_t display_width(std::string_view text);

} // namespace kirsch::diag
