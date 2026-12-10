// ランタイムが表示するメッセージの言語（panic・リークの報告など）。
//
//   KIRSCH_MSG("0 で割った", "division by zero")
//
// kirsch は、メッセージの言語が日本語のとき（kirsch.toml の `[package] lang = "ja"` か
// 環境変数 KIRSCH_LANG=ja。compiler/i18n/i18n.hpp）、生成した C++ を KIRSCH_LANG_JA を定義して
// コンパイルする。定義していなければ英語。
#pragma once

#if defined(KIRSCH_LANG_JA)
#define KIRSCH_MSG(ja, en) ja
#else
#define KIRSCH_MSG(ja, en) en
#endif
