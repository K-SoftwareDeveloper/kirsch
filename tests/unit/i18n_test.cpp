// メッセージの言語（i18n/i18n.hpp）のテスト。
#include "i18n/i18n.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>

namespace i18n = kirsch::i18n;
using i18n::Language;

namespace {

// テストの間だけ言語を変え、終わったら元に戻す（ほかのテストは日本語で走る）。
class LanguageGuard {
public:
    explicit LanguageGuard(Language language) : saved_(i18n::language()) {
        i18n::set_language(language);
    }

    LanguageGuard(const LanguageGuard&) = delete;
    LanguageGuard& operator=(const LanguageGuard&) = delete;

    ~LanguageGuard() { i18n::set_language(saved_); }

private:
    Language saved_;
};

// テストの間だけ環境変数 KIRSCH_LANG を変え、終わったら元に戻す。
class EnvGuard {
public:
    explicit EnvGuard(const char* value) {
        if (const char* old = std::getenv("KIRSCH_LANG")) { // NOLINT(concurrency-mt-unsafe)
            saved_ = old;
        }
        set(value);
    }

    EnvGuard(const EnvGuard&) = delete;
    EnvGuard& operator=(const EnvGuard&) = delete;

    ~EnvGuard() { set(saved_ ? saved_->c_str() : nullptr); }

private:
    static void set(const char* value) {
        if (value != nullptr) {
            ::setenv("KIRSCH_LANG", value, 1); // NOLINT(concurrency-mt-unsafe)
        } else {
            ::unsetenv("KIRSCH_LANG"); // NOLINT(concurrency-mt-unsafe)
        }
    }

    std::optional<std::string> saved_;
};

} // namespace

TEST_CASE("言語の名前", "[i18n]") {
    CHECK(i18n::parse_language("en") == Language::English);
    CHECK(i18n::parse_language("ja") == Language::Japanese);
    CHECK_FALSE(i18n::parse_language("EN").has_value());
    CHECK_FALSE(i18n::parse_language("").has_value());
}

TEST_CASE("対訳の表", "[i18n]") {
    REQUIRE(i18n::catalog_size() > 900);
    for (std::size_t i = 0; i < i18n::catalog_size(); ++i) {
        const auto [ja, en] = i18n::catalog_entry(i);
        CHECK_FALSE(en.empty());
        CHECK(i18n::english(ja) == en.data());
    }
    CHECK(i18n::english("この文には対訳がない") == nullptr);
}

TEST_CASE("選んだ言語で文を出す", "[i18n]") {
    {
        const LanguageGuard guard{Language::English};
        CHECK(std::string_view{i18n::tr("型が一致しない")} == "mismatched types");
        CHECK(i18n::format("`{}` が見つからない", "x") == "`x` not found");
        // 英語の語順に合わせて引数を並べ替える
        CHECK(i18n::format("`{}` が interface `{}` のメソッド `{}` を実装していない", "C", "Shape",
                           "draw") == "`C` does not implement method `draw` of interface `Shape`");
        // 対訳がなければ日本語のまま
        CHECK(std::string_view{i18n::tr("この文には対訳がない")} == "この文には対訳がない");
        CHECK(i18n::format("対訳がない {}", 1) == "対訳がない 1");
    }
    {
        const LanguageGuard guard{Language::Japanese};
        CHECK(std::string_view{i18n::tr("型が一致しない")} == "型が一致しない");
        CHECK(i18n::format("`{}` が見つからない", "x") == "`x` が見つからない");
    }
}

TEST_CASE("言語の決め方", "[i18n]") {
    const LanguageGuard restore{i18n::language()};
    {
        // KIRSCH_LANG がなければ kirsch.toml の lang、それもなければ英語
        const EnvGuard env{nullptr};
        i18n::choose_language(std::nullopt);
        CHECK(i18n::language() == Language::English);
        i18n::choose_language(Language::Japanese);
        CHECK(i18n::language() == Language::Japanese);
    }
    {
        // KIRSCH_LANG を優先する
        const EnvGuard env{"en"};
        i18n::choose_language(Language::Japanese);
        CHECK(i18n::language() == Language::English);
    }
    {
        // 知らない値の KIRSCH_LANG は使わない
        const EnvGuard env{"fr"};
        i18n::choose_language(Language::Japanese);
        CHECK(i18n::language() == Language::Japanese);
    }
}
