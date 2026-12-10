#pragma once

// kirsch が表示するメッセージの言語（英語と日本語）。
//
// メッセージは日本語でソースに書き、英語の対訳を messages_en.inc（日本語 → 英語の表）に置く
// （gettext の msgid と同じ考え方）。表示するときに、選んだ言語の文を使う。
//
//   i18n::tr("ファイルが見つからない")                 文字列そのまま（const char*）
//   i18n::format("`{}` が見つからない", name)          std::format と同じ。日本語の書式は
//                                                      コンパイル時に検査する
//
// 言語は、環境変数 KIRSCH_LANG（en / ja）、なければプロジェクトの kirsch.toml の
// `[package] lang`（driver/manifest.hpp）、どちらもなければ英語。
//
// 対訳がないメッセージは日本語のまま出す。tools/i18n.py check で、ソースの日本語のメッセージに
// すべて対訳があることを確かめる（テストでも確かめる）。

#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace kirsch::i18n {

enum class Language : unsigned char { English, Japanese };

// 今の言語。
[[nodiscard]] Language language();

// 言語を決める。
void set_language(Language language);

// プロジェクトの設定 project（kirsch.toml の lang）で言語を決める。環境変数 KIRSCH_LANG が
// あればそちらを優先し、どちらもなければ英語。
void choose_language(std::optional<Language> project);

// "en" / "ja" を言語にする。知らない名前なら nullopt。
[[nodiscard]] std::optional<Language> parse_language(std::string_view name);

// 環境変数 KIRSCH_LANG で決めた言語。なければ nullopt。
[[nodiscard]] std::optional<Language> language_from_environment();

// ja（日本語の文）の、今の言語での文。英語で対訳がなければ ja のまま。
[[nodiscard]] const char* tr(const char* ja);

// 日本語の文 ja の英語の対訳。なければ nullptr（テストと tools/i18n.py が使う）。
[[nodiscard]] const char* english(std::string_view ja);

// 対訳の表の大きさ（テスト用）。
[[nodiscard]] std::size_t catalog_size();

// 対訳の表の i 番目（日本語, 英語）（テスト用）。
[[nodiscard]] std::pair<std::string_view, std::string_view> catalog_entry(std::size_t i);

// std::format と同じ。fmt は日本語の書式で、今の言語が英語なら対訳の書式で書式化する。
template <class... Args>
[[nodiscard]] std::string format(std::format_string<Args...> fmt, Args&&... args) {
    const std::string_view ja = fmt.get();
    if (language() == Language::English) {
        if (const char* en = english(ja)) {
            return std::vformat(en, std::make_format_args(args...));
        }
    }
    return std::format(fmt, std::forward<Args>(args)...);
}

} // namespace kirsch::i18n
