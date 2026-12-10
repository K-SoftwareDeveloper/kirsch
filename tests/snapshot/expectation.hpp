#pragma once

// スナップショットテスト（tests/cases/*.kirsch）の期待値の読み取りと、実行結果との比較。
// 書き方は tests/cases/README.md を参照。

#include <expected>
#include <string>
#include <string_view>
#include <vector>

namespace kirsch::snapshot {

// .kirsch ファイルのコメントに書かれた期待値。
// output と error_codes の両方が空でないことはない。
struct Expectations {
    // `// expect: ...` の並び。プログラムの標準出力の各行と順に比べる。
    std::vector<std::string> output;
    // `// expect-error: ...` の並び。どれもコンパイラの標準エラー出力に現れなければならない。
    std::vector<std::string> error_codes;
    // `// expect-warning: ...` の並び。どれもコンパイラの標準エラー出力に現れなければならない
    // （output とも error_codes とも一緒に書ける）。
    std::vector<std::string> warning_codes;
};

// `kirsch run <file>` を実行した結果。
struct RunResult {
    int exit_code = 0;
    std::string out;
    std::string err;
};

// ソースのコメントから期待値を読み取る。
// 書き方の誤り（未知の指示、expect と expect-error の混在、期待値が1つもない等）は
// エラーメッセージを返す。
[[nodiscard]] std::expected<Expectations, std::string> parse_expectations(std::string_view source);

// 実行結果が期待値どおりか調べる。違っていれば、何が違うかの説明を返す。
[[nodiscard]] std::expected<void, std::string> check(const Expectations& expected,
                                                     const RunResult& actual);

// 出力を行に分ける。末尾の改行の有無は区別しない。行末の '\r' は取り除く。
[[nodiscard]] std::vector<std::string> split_lines(std::string_view text);

} // namespace kirsch::snapshot
