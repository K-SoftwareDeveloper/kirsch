#pragma once

// エラーメッセージ（診断）のデータと、それを集める DiagnosticEngine。
//
// 診断はまず Diagnostic として組み立てて DiagnosticEngine に渡す。
// 文字列にするのは表示する側（render.hpp の render()）の仕事。
//
//   engine.report(Diagnostic::error(Code::TypeMismatch, "型が一致しない")
//                     .primary(init_span, "i32 の値を i64 の変数に入れられない")
//                     .secondary(type_span, "ここで i64 と宣言している")
//                     .help("i64(a) と書いて明示的に変換する"));

#include "diag/code.hpp"
#include "source/source_manager.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace kirsch::diag {

enum class Severity : std::uint8_t {
    Error,
    Warning,
};

// ソースの範囲に引く下線と、その横に書く説明。
struct Label {
    source::Span span;
    // 空なら下線だけを引く。
    std::string message;
    // 主ラベル（エラーの場所そのもの）は `^`、副ラベル（関係する場所）は `-` で下線を引く。
    bool primary = false;
};

// 診断の後ろに付ける `= note: ...` / `= help: ...`。
struct SubMessage {
    enum class Kind : std::uint8_t {
        Note, // 補足の説明
        Help, // 直し方の提案
    };

    Kind kind;
    std::string text;
};

struct Diagnostic {
    Severity severity = Severity::Error;
    Code code{};
    // 1 行目に出す、何が問題かの説明。
    std::string message;
    // 追加する順は関係ない（表示するときにファイル・行・列の順に並べ直す）。
    // 主ラベルは普通 1 つ。最初の主ラベルの位置を `--> file:line:column` に出す。
    // ラベルが 1 つもないときは、ソースの抜粋を出さない（ファイルを読めないときなど）。
    std::vector<Label> labels;
    // 追加した順に表示する。
    std::vector<SubMessage> children;

    [[nodiscard]] static Diagnostic error(Code code, std::string message) {
        return {
            .severity = Severity::Error,
            .code = code,
            .message = std::move(message),
            .labels = {},
            .children = {},
        };
    }

    [[nodiscard]] static Diagnostic warning(Code code, std::string message) {
        return {
            .severity = Severity::Warning,
            .code = code,
            .message = std::move(message),
            .labels = {},
            .children = {},
        };
    }

    // 以下は、一時オブジェクトにも変数にも続けて呼べるように自身を返す。

    template <typename Self>
    Self&& primary(this Self&& self, source::Span span, std::string label_message = {}) {
        self.add_label(span, std::move(label_message), true);
        return std::forward<Self>(self);
    }

    template <typename Self>
    Self&& secondary(this Self&& self, source::Span span, std::string label_message = {}) {
        self.add_label(span, std::move(label_message), false);
        return std::forward<Self>(self);
    }

    template <typename Self>
    Self&& note(this Self&& self, std::string text) {
        self.add_child(SubMessage::Kind::Note, std::move(text));
        return std::forward<Self>(self);
    }

    template <typename Self>
    Self&& help(this Self&& self, std::string text) {
        self.add_child(SubMessage::Kind::Help, std::move(text));
        return std::forward<Self>(self);
    }

    // 最初に追加した主ラベル。なければ nullptr。
    [[nodiscard]] const Label* primary_label() const;

private:
    void add_label(source::Span span, std::string label_message, bool is_primary);
    void add_child(SubMessage::Kind kind, std::string text);
};

// ソースファイルを読み込めなかったことを表す診断（E0001 / E0002）。
[[nodiscard]] Diagnostic load_error_diagnostic(const source::LoadError& error);

// コンパイル中に出た診断を、報告された順にためておく。
// 構文解析などはエラーを見つけても止まらずに続けるので、ここに複数のエラーがたまる。
class DiagnosticEngine {
public:
    void report(Diagnostic diagnostic);

    [[nodiscard]] const std::vector<Diagnostic>& diagnostics() const { return diagnostics_; }

    [[nodiscard]] std::size_t error_count() const { return error_count_; }

    [[nodiscard]] std::size_t warning_count() const { return warning_count_; }

    [[nodiscard]] bool has_errors() const { return error_count_ > 0; }

private:
    std::vector<Diagnostic> diagnostics_;
    std::size_t error_count_ = 0;
    std::size_t warning_count_ = 0;
};

} // namespace kirsch::diag
