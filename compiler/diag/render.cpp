#include "diag/render.hpp"

#include "platform/platform.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <format>
#include <iterator>
#include <span>
#include <string>
#include <vector>

namespace kirsch::diag {

namespace {

// ---------------------------------------------------------------------------
// 表示幅
// ---------------------------------------------------------------------------

constexpr std::uint32_t kTabWidth = 4;
constexpr std::string_view kReplacementCharacter = "\xEF\xBF\xBD"; // U+FFFD

struct CodePointRange {
    char32_t first;
    char32_t last;
};

// 表を短く書くため
consteval CodePointRange range(char32_t first, char32_t last) {
    return {.first = first, .last = last};
}

// 幅 0 の文字（結合文字、ゼロ幅の空白・接続子、異体字セレクタなど）。
constexpr std::array kZeroWidthRanges{
    range(0x0300, 0x036F), range(0x0483, 0x0489), range(0x0591, 0x05BD), range(0x0610, 0x061A),
    range(0x064B, 0x065F), range(0x0670, 0x0670), range(0x06D6, 0x06DC), range(0x0E31, 0x0E31),
    range(0x0E34, 0x0E3A), range(0x0E47, 0x0E4E), range(0x1AB0, 0x1AFF), range(0x1DC0, 0x1DFF),
    range(0x200B, 0x200F), range(0x20D0, 0x20FF), range(0x302A, 0x302D), range(0x3099, 0x309A),
    range(0xFE00, 0xFE0F), range(0xFE20, 0xFE2F), range(0xFEFF, 0xFEFF), range(0xE0100, 0xE01EF),
};

// 幅 2 の文字（East Asian Width が W / F のうち、よく使う範囲。絵文字を含む）。
constexpr std::array kWideRanges{
    range(0x1100, 0x115F),   range(0x231A, 0x231B),   range(0x2329, 0x232A),
    range(0x23E9, 0x23EC),   range(0x23F0, 0x23F0),   range(0x23F3, 0x23F3),
    range(0x25FD, 0x25FE),   range(0x2614, 0x2615),   range(0x2648, 0x2653),
    range(0x267F, 0x267F),   range(0x2693, 0x2693),   range(0x26A1, 0x26A1),
    range(0x26AA, 0x26AB),   range(0x26BD, 0x26BE),   range(0x26C4, 0x26C5),
    range(0x26CE, 0x26CE),   range(0x26D4, 0x26D4),   range(0x26EA, 0x26EA),
    range(0x26F2, 0x26F3),   range(0x26F5, 0x26F5),   range(0x26FA, 0x26FA),
    range(0x26FD, 0x26FD),   range(0x2705, 0x2705),   range(0x270A, 0x270B),
    range(0x2728, 0x2728),   range(0x274C, 0x274C),   range(0x274E, 0x274E),
    range(0x2753, 0x2755),   range(0x2757, 0x2757),   range(0x2795, 0x2797),
    range(0x27B0, 0x27B0),   range(0x27BF, 0x27BF),   range(0x2B1B, 0x2B1C),
    range(0x2B50, 0x2B50),   range(0x2B55, 0x2B55),   range(0x2E80, 0x303E),
    range(0x3041, 0x33FF),   range(0x3400, 0x4DBF),   range(0x4E00, 0x9FFF),
    range(0xA000, 0xA4CF),   range(0xA960, 0xA97F),   range(0xAC00, 0xD7A3),
    range(0xF900, 0xFAFF),   range(0xFE10, 0xFE19),   range(0xFE30, 0xFE6F),
    range(0xFF00, 0xFF60),   range(0xFFE0, 0xFFE6),   range(0x16FE0, 0x16FE4),
    range(0x17000, 0x18CFF), range(0x1B000, 0x1B2FF), range(0x1F004, 0x1F004),
    range(0x1F0CF, 0x1F0CF), range(0x1F18E, 0x1F18E), range(0x1F191, 0x1F19A),
    range(0x1F200, 0x1F2FF), range(0x1F300, 0x1F64F), range(0x1F680, 0x1F6FF),
    range(0x1F7E0, 0x1F7EB), range(0x1F90C, 0x1F9FF), range(0x1FA70, 0x1FAFF),
    range(0x20000, 0x2FFFD), range(0x30000, 0x3FFFD),
};

// 二分探索するので、範囲は昇順に並び、重ならないこと
consteval bool is_sorted_ranges(std::span<const CodePointRange> ranges) {
    const CodePointRange* previous = nullptr;
    for (const CodePointRange& r : ranges) {
        if (r.first > r.last || (previous != nullptr && previous->last >= r.first)) {
            return false;
        }
        previous = &r;
    }
    return true;
}

static_assert(is_sorted_ranges(kZeroWidthRanges));
static_assert(is_sorted_ranges(kWideRanges));

bool in_ranges(std::span<const CodePointRange> ranges, char32_t cp) {
    // cp より大きい first を持つ最初の範囲の、1 つ前の範囲に入っているか
    const auto it = std::ranges::upper_bound(ranges, cp, {}, &CodePointRange::first);
    return it != ranges.begin() && cp <= std::prev(it)->last;
}

// 端末にそのまま出すと表示が崩れたり、見た目と中身が食い違ったりする文字。
// U+FFFD に置き換えて表示する。
// （制御文字と、Trojan Source 攻撃に使われる双方向テキストの制御文字）
bool must_replace(char32_t cp) {
    return (cp < 0x20 && cp != '\t') || (cp >= 0x7F && cp <= 0x9F) ||
           (cp >= 0x202A && cp <= 0x202E) || (cp >= 0x2066 && cp <= 0x2069);
}

std::uint32_t code_point_width(char32_t cp) {
    if (cp == '\t') {
        return kTabWidth;
    }
    if (must_replace(cp)) {
        return 1;
    }
    if (in_ranges(kZeroWidthRanges, cp)) {
        return 0;
    }
    if (in_ranges(kWideRanges, cp)) {
        return 2;
    }
    return 1;
}

struct DecodedCodePoint {
    char32_t value;
    std::size_t length; // バイト数
};

// text[pos] から始まる UTF-8 の 1 文字。
// 正しくない並びは 1 バイトずつ U+FFFD として扱う（ソースは検査済みなので本来は起きない）。
DecodedCodePoint decode(std::string_view text, std::size_t pos) {
    const auto lead = static_cast<unsigned char>(text.at(pos));
    std::size_t length = 0;
    char32_t value = 0;
    if (lead < 0x80U) {
        return {.value = lead, .length = 1};
    }
    if (lead >= 0xF0U) {
        length = 4;
        value = lead & 0x07U;
    } else if (lead >= 0xE0U) {
        length = 3;
        value = lead & 0x0FU;
    } else if (lead >= 0xC0U) {
        length = 2;
        value = lead & 0x1FU;
    } else {
        return {.value = 0xFFFD, .length = 1};
    }
    if (pos + length > text.size()) {
        return {.value = 0xFFFD, .length = 1};
    }
    for (std::size_t k = 1; k < length; ++k) {
        value = (value << 6U) | (static_cast<unsigned char>(text.at(pos + k)) & 0x3FU);
    }
    return {.value = value, .length = length};
}

// text の先頭から byte_offset バイト目までを表示したときの幅。
std::uint32_t display_column(std::string_view text, std::size_t byte_offset) {
    std::uint32_t width = 0;
    for (std::size_t pos = 0; pos < byte_offset && pos < text.size();) {
        const DecodedCodePoint cp = decode(text, pos);
        width += code_point_width(cp.value);
        pos += cp.length;
    }
    return width;
}

// ソースの 1 行を、端末に出せる形にする（タブを空白に、危ない文字を U+FFFD に）。
// 行末の空白は取り除く。
std::string display_text(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (std::size_t pos = 0; pos < text.size();) {
        const DecodedCodePoint cp = decode(text, pos);
        if (cp.value == '\t') {
            out.append(kTabWidth, ' ');
        } else if (must_replace(cp.value)) {
            out += kReplacementCharacter;
        } else {
            out += text.substr(pos, cp.length);
        }
        pos += cp.length;
    }
    out.erase(out.find_last_not_of(' ') + 1);
    return out;
}

// ---------------------------------------------------------------------------
// 色
// ---------------------------------------------------------------------------

constexpr std::string_view kStyleReset = "\x1b[0m";
constexpr std::string_view kStyleBold = "\x1b[1m";
constexpr std::string_view kStyleRed = "\x1b[1;31m";
constexpr std::string_view kStyleYellow = "\x1b[1;33m";
constexpr std::string_view kStyleBlue = "\x1b[1;34m"; // 行番号・区切り・副ラベル

void append_styled(std::string& out, std::string_view text, std::string_view style, bool color) {
    if (color && !style.empty()) {
        out += style;
        out += text;
        out += kStyleReset;
    } else {
        out += text;
    }
}

std::string_view severity_name(Severity severity) {
    switch (severity) {
        case Severity::Error:
            return "error";
        case Severity::Warning:
            return "warning";
    }
    std::abort();
}

std::string_view severity_style(Severity severity) {
    switch (severity) {
        case Severity::Error:
            return kStyleRed;
        case Severity::Warning:
            return kStyleYellow;
    }
    std::abort();
}

std::string_view sub_message_name(SubMessage::Kind kind) {
    switch (kind) {
        case SubMessage::Kind::Note:
            return "note";
        case SubMessage::Kind::Help:
            return "help";
    }
    std::abort();
}

// ---------------------------------------------------------------------------
// ソースの抜粋
// ---------------------------------------------------------------------------

// 1 行の中の下線。列は表示上の位置（0 始まり）で、[start, end) を引く。
struct Annotation {
    std::uint32_t line;
    std::uint32_t start;
    std::uint32_t end; // start < end
    bool primary;
    std::string_view message;
};

// 1 つのファイルに引く下線のまとまり。
struct FileSection {
    const source::SourceFile* file;
    // `--> file:line:column` に出す位置
    std::uint32_t location;
    std::vector<Annotation> annotations;
};

// label を、行ごとの Annotation に分けて section に足す。
// 複数行にまたがる範囲は、最初の行（範囲の始まりから行末まで）と
// 最後の行（字下げの後から範囲の終わりまで）に下線を引き、説明は最後の行に付ける。
void add_annotations(FileSection& section, const Label& label) {
    const source::SourceFile& file = *section.file;
    const std::uint32_t begin = label.span.begin;
    const std::uint32_t end = std::max(label.span.end, begin);
    if (end > file.size()) {
        std::abort(); // 前提条件の違反
    }

    // offset が line 行目のどの列か（行の外を指すときは行の端に寄せる）
    const auto column = [&file](std::uint32_t line, std::uint32_t offset) {
        const std::string_view text = file.line_text(line);
        const std::uint32_t line_start = file.line_start(line);
        const auto line_end = static_cast<std::uint32_t>(line_start + text.size());
        return display_column(text, std::clamp(offset, line_start, line_end) - line_start);
    };

    const std::uint32_t first_line = file.line_column(begin).line;
    // 範囲が改行で終わるときは、その改行のある行を最後の行とする
    const std::uint32_t last_line = end > begin ? file.line_column(end - 1).line : first_line;

    if (first_line == last_line) {
        const std::uint32_t start = column(first_line, begin);
        section.annotations.push_back({
            .line = first_line,
            .start = start,
            .end = std::max(column(first_line, end), start + 1),
            .primary = label.primary,
            .message = label.message,
        });
        return;
    }

    const std::uint32_t first_start = column(first_line, begin);
    section.annotations.push_back({
        .line = first_line,
        .start = first_start,
        .end = std::max(display_width(file.line_text(first_line)), first_start + 1),
        .primary = label.primary,
        .message = {},
    });

    const std::string_view last_text = file.line_text(last_line);
    const std::size_t indent = last_text.find_first_not_of(" \t");
    const std::uint32_t last_start =
        indent == std::string_view::npos ? 0 : display_column(last_text, indent);
    section.annotations.push_back({
        .line = last_line,
        .start = last_start,
        .end = std::max(column(last_line, end), last_start + 1),
        .primary = label.primary,
        .message = label.message,
    });
}

// ラベルをファイルごとに分ける。代表のラベル（主ラベル、なければ最初のラベル）のファイルが先頭で、
// 残りはラベルに最初に現れた順。
std::vector<FileSection> build_sections(const Diagnostic& diagnostic,
                                        const source::SourceManager& sources) {
    std::vector<FileSection> sections;
    if (diagnostic.labels.empty()) {
        return sections;
    }
    const Label* lead = diagnostic.primary_label();
    if (lead == nullptr) {
        lead = &diagnostic.labels.front();
    }
    sections.push_back({
        .file = &sources.file(lead->span.file),
        .location = lead->span.begin,
        .annotations = {},
    });

    for (const Label& label : diagnostic.labels) {
        auto it = std::ranges::find(sections, label.span.file,
                                    [](const FileSection& s) { return s.file->id(); });
        if (it == sections.end()) {
            sections.push_back({
                .file = &sources.file(label.span.file),
                .location = label.span.begin,
                .annotations = {},
            });
            it = std::prev(sections.end());
        } else if (it != sections.begin()) {
            it->location = std::min(it->location, label.span.begin);
        }
        add_annotations(*it, label);
    }

    for (FileSection& section : sections) {
        std::ranges::sort(section.annotations, [](const Annotation& a, const Annotation& b) {
            if (a.line != b.line) {
                return a.line < b.line;
            }
            if (a.start != b.start) {
                return a.start < b.start;
            }
            return a.end < b.end;
        });
    }
    return sections;
}

// 区切り線の右側の 1 行を、表示上の列を数えながら組み立てる。
class Row {
public:
    explicit Row(bool color) : color_{color} {}

    // column まで空白で埋めてから text（表示幅 width）を書く。
    void put(std::uint32_t column, std::string_view text, std::uint32_t width,
             std::string_view style) {
        if (column > column_) {
            text_.append(column - column_, ' ');
            column_ = column;
        }
        append_styled(text_, text, style, color_);
        column_ += width;
    }

    [[nodiscard]] const std::string& text() const { return text_; }

private:
    bool color_;
    std::string text_;
    std::uint32_t column_ = 0;
};

class Renderer {
public:
    Renderer(const Diagnostic& diagnostic, const source::SourceManager& sources,
             const RenderOptions& options)
        : diagnostic_{&diagnostic}, sections_{build_sections(diagnostic, sources)},
          color_{options.color} {
        for (const FileSection& section : sections_) {
            for (const Annotation& annotation : section.annotations) {
                gutter_width_ =
                    std::max(gutter_width_,
                             static_cast<std::uint32_t>(std::to_string(annotation.line).size()));
            }
        }
    }

    std::string render() {
        render_header();
        for (std::size_t i = 0; i < sections_.size(); ++i) {
            render_section(sections_.at(i), i == 0);
        }
        if (!sections_.empty() && !diagnostic_->children.empty()) {
            render_gutter_line({});
        }
        for (const SubMessage& child : diagnostic_->children) {
            render_sub_message(child);
        }
        return std::move(out_);
    }

private:
    void styled(std::string_view text, std::string_view style) {
        append_styled(out_, text, style, color_);
    }

    void pad(std::uint32_t width) { out_.append(width, ' '); }

    std::string_view label_style(bool primary) const {
        return primary ? severity_style(diagnostic_->severity) : kStyleBlue;
    }

    // error[E0001]: メッセージ
    void render_header() {
        styled(
            std::format("{}[{}]", severity_name(diagnostic_->severity), code_id(diagnostic_->code)),
            severity_style(diagnostic_->severity));
        styled(std::format(": {}", diagnostic_->message), kStyleBold);
        out_ += '\n';
    }

    // 行番号の欄が空の行。content が空でなければ区切り線の後ろに書く。
    void render_gutter_line(std::string_view content) {
        pad(gutter_width_);
        styled(" |", kStyleBlue);
        if (!content.empty()) {
            out_ += ' ';
            out_ += content;
        }
        out_ += '\n';
    }

    void render_source_line(const source::SourceFile& file, std::uint32_t line) {
        styled(std::format("{:>{}} |", line, gutter_width_), kStyleBlue);
        const std::string text = display_text(file.line_text(line));
        if (!text.empty()) {
            out_ += ' ';
            out_ += text;
        }
        out_ += '\n';
    }

    void render_section(const FileSection& section, bool is_first) {
        const source::LineColumn location = section.file->line_column(section.location);
        pad(gutter_width_);
        styled(is_first ? "--> " : "::: ", kStyleBlue);
        out_ += std::format("{}:{}:{}\n", section.file->path(), location.line, location.column);
        render_gutter_line({});

        const std::vector<Annotation>& annotations = section.annotations;
        std::uint32_t previous_line = 0;
        for (auto it = annotations.begin(); it != annotations.end();) {
            const std::uint32_t line = it->line;
            const auto line_end = std::find_if(
                it, annotations.end(), [line](const Annotation& a) { return a.line != line; });

            // 前に表示した行との間: 1 行だけならそのまま見せ、それより多ければ省略する
            if (previous_line != 0 && line == previous_line + 2) {
                render_source_line(*section.file, previous_line + 1);
            } else if (previous_line != 0 && line > previous_line + 2) {
                styled("...", kStyleBlue);
                out_ += '\n';
            }
            render_source_line(*section.file, line);
            render_annotations(std::span{it, line_end});

            previous_line = line;
            it = line_end;
        }
    }

    // 1 行分の下線と説明。annotations は start の順に並んでいること。
    //
    //   |     foo(a, b)
    //   |         -  ^ 右端の説明は下線の横に
    //   |         |
    //   |         残りの説明は下に、縦線でつないで書く
    void render_annotations(std::span<const Annotation> annotations) {
        std::uint32_t max_end = 0;
        for (const Annotation& a : annotations) {
            max_end = std::max(max_end, a.end);
        }

        // 各マスにどの下線を引くか（重なったら主ラベルを優先する）
        std::vector<const Annotation*> owners(max_end, nullptr);
        for (const Annotation& a : annotations) {
            for (std::uint32_t c = a.start; c < a.end; ++c) {
                if (owners.at(c) == nullptr || (a.primary && !owners.at(c)->primary)) {
                    owners.at(c) = &a;
                }
            }
        }

        Row underline{color_};
        for (std::uint32_t c = 0; c < max_end;) {
            const Annotation* owner = owners.at(c);
            std::uint32_t run_end = c + 1;
            while (run_end < max_end && owners.at(run_end) == owner) {
                ++run_end;
            }
            if (owner != nullptr) {
                const std::string marks(run_end - c, owner->primary ? '^' : '-');
                underline.put(c, marks, run_end - c, label_style(owner->primary));
            }
            c = run_end;
        }

        const Annotation& last = annotations.back();
        if (!last.message.empty()) {
            underline.put(max_end + 1, last.message, display_width(last.message),
                          label_style(last.primary));
        }
        render_gutter_line(underline.text());

        // 下線の横に書けなかった説明
        std::vector<const Annotation*> pending;
        for (const Annotation& a : annotations.first(annotations.size() - 1)) {
            if (!a.message.empty()) {
                pending.push_back(&a);
            }
        }
        if (pending.empty()) {
            return;
        }

        Row connectors{color_};
        for (const Annotation* a : pending) {
            connectors.put(a->start, "|", 1, label_style(a->primary));
        }
        render_gutter_line(connectors.text());

        for (std::size_t i = pending.size(); i-- > 0;) {
            Row row{color_};
            for (std::size_t j = 0; j < i; ++j) {
                row.put(pending.at(j)->start, "|", 1, label_style(pending.at(j)->primary));
            }
            const Annotation& a = *pending.at(i);
            row.put(a.start, a.message, display_width(a.message), label_style(a.primary));
            render_gutter_line(row.text());
        }
    }

    // = note: 説明
    void render_sub_message(const SubMessage& child) {
        const std::string_view name = sub_message_name(child.kind);
        pad(gutter_width_);
        styled(" = ", kStyleBlue);
        styled(name, kStyleBold);
        out_ += ": ";

        // 2 行目以降は 1 行目の本文の先頭にそろえる
        const std::string indent(gutter_width_ + 3 + name.size() + 2, ' ');
        std::string_view rest = child.text;
        for (std::size_t newline = rest.find('\n'); newline != std::string_view::npos;
             newline = rest.find('\n')) {
            out_ += rest.substr(0, newline);
            out_ += '\n';
            out_ += indent;
            rest.remove_prefix(newline + 1);
        }
        out_ += rest;
        out_ += '\n';
    }

    const Diagnostic* diagnostic_;
    std::vector<FileSection> sections_;
    bool color_;
    std::uint32_t gutter_width_ = 0;
    std::string out_;
};

} // namespace

std::string render(const Diagnostic& diagnostic, const source::SourceManager& sources,
                   const RenderOptions& options) {
    return Renderer{diagnostic, sources, options}.render();
}

bool should_use_color(std::FILE* stream) {
    if (const char* no_color = std::getenv("NO_COLOR"); no_color != nullptr && *no_color != '\0') {
        return false;
    }
    if (const char* term = std::getenv("TERM");
        term != nullptr && std::string_view{term} == "dumb") {
        return false;
    }
    return platform::is_terminal(stream);
}

std::uint32_t display_width(std::string_view text) {
    return display_column(text, text.size());
}

} // namespace kirsch::diag
