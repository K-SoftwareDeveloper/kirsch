#include "i18n/i18n.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <string_view>
#include <utility>

namespace kirsch::i18n {

namespace {

struct Entry {
    std::string_view ja;
    std::string_view en;
};

// 日本語 → 英語の表（messages_en.inc。tools/i18n.py が並べ替えて書く）
constexpr auto kCatalog = std::to_array<Entry>({
#include "i18n/messages_en.inc"
});

constexpr bool sorted_by_japanese() {
    for (std::size_t i = 1; i < kCatalog.size(); ++i) {
        if (!(kCatalog.at(i - 1).ja < kCatalog.at(i).ja)) {
            return false;
        }
    }
    return true;
}

static_assert(sorted_by_japanese(), "messages_en.inc は日本語の順に並べ、重複させない");

// 0: まだ決めていない、1: 英語、2: 日本語
std::atomic<int> g_language{0};

constexpr int encode(Language language) {
    return language == Language::English ? 1 : 2;
}

} // namespace

std::optional<Language> parse_language(std::string_view name) {
    if (name == "en") {
        return Language::English;
    }
    if (name == "ja") {
        return Language::Japanese;
    }
    return std::nullopt;
}

std::optional<Language> language_from_environment() {
    // 起動の直後に読むだけで、環境変数を書き換えるスレッドはない
    const char* value = std::getenv("KIRSCH_LANG"); // NOLINT(concurrency-mt-unsafe)
    if (value == nullptr) {
        return std::nullopt;
    }
    return parse_language(value);
}

Language language() {
    int current = g_language.load(std::memory_order_relaxed);
    if (current == 0) {
        current = encode(language_from_environment().value_or(Language::English));
        g_language.store(current, std::memory_order_relaxed);
    }
    return current == 1 ? Language::English : Language::Japanese;
}

void set_language(Language language) {
    g_language.store(encode(language), std::memory_order_relaxed);
}

void choose_language(std::optional<Language> project) {
    set_language(
        language_from_environment().or_else([&] { return project; }).value_or(Language::English));
}

const char* english(std::string_view ja) {
    const auto* it = std::ranges::lower_bound(kCatalog, ja, {}, &Entry::ja);
    if (it == kCatalog.end() || it->ja != ja) {
        return nullptr;
    }
    // 表の英語は文字列リテラルなので、末尾に 0 がある
    return it->en.data();
}

const char* tr(const char* ja) {
    if (language() == Language::English) {
        if (const char* en = english(ja)) {
            return en;
        }
    }
    return ja;
}

std::size_t catalog_size() {
    return kCatalog.size();
}

std::pair<std::string_view, std::string_view> catalog_entry(std::size_t i) {
    return {kCatalog.at(i).ja, kCatalog.at(i).en};
}

} // namespace kirsch::i18n
