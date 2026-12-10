#pragma once

// ソース管理: .kirsch ファイルの読み込みと、位置情報（行・列）の計算。
//
// 字句解析から後の段階では、位置をファイル内のバイトオフセット（Location / Span）で持ち回る。
// エラーメッセージを出すときにだけ、SourceFile::line_column() で行・列に直す。

#include <cstdint>
#include <expected>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace kirsch::source {

// kirsch のソースファイルの拡張子と、パッケージの入口のファイル名（src/ の下）。
inline constexpr std::string_view kExtension = ".kirsch";
inline constexpr std::string_view kMainFile = "main.kirsch";
inline constexpr std::string_view kLibFile = "lib.kirsch";

// SourceManager に登録したファイルの番号。登録した順に 0, 1, 2, ... と振る。
enum class FileId : std::uint32_t {};

// ファイル内の1点。offset はファイル先頭からのバイト数で、0 以上 ファイルの大きさ 以下
// （ファイルの大きさと等しいときはファイルの終わりを指す）。
struct Location {
    FileId file{};
    std::uint32_t offset = 0;

    friend bool operator==(const Location&, const Location&) = default;
};

// ファイル内の範囲 [begin, end)。単位はバイト。
struct Span {
    FileId file{};
    std::uint32_t begin = 0;
    std::uint32_t end = 0;

    [[nodiscard]] Location begin_location() const { return {.file = file, .offset = begin}; }

    [[nodiscard]] Location end_location() const { return {.file = file, .offset = end}; }

    [[nodiscard]] std::uint32_t size() const { return end - begin; }

    friend bool operator==(const Span&, const Span&) = default;
};

// 人が読むための位置。どちらも 1 始まり。
//
// - line: 改行は "\n" と "\r\n"。単独の "\r" は改行として扱わない。
// - column: 行頭からの Unicode のコードポイントの数 + 1。タブも全角文字も 1 文字と数える
//   （画面上の幅に直すのはエラーメッセージを表示する側の仕事）。
struct LineColumn {
    std::uint32_t line = 1;
    std::uint32_t column = 1;

    friend bool operator==(const LineColumn&, const LineColumn&) = default;
};

// 読み込んだ1つのソースファイル。内容は UTF-8 であることを確認済み。
//
// 各メソッドの引数が前提条件（範囲）を満たさないときは、プログラムを異常終了する。
class SourceFile {
public:
    // text は UTF-8 として正しく、大きさが SourceManager::kMaxFileSize 以下であること。
    // 先頭の BOM はすでに取り除いてあること。
    SourceFile(FileId id, std::string path, std::string text);

    [[nodiscard]] FileId id() const { return id_; }

    // 読み込むときに指定したパス（エラーメッセージにはこれを表示する）。
    [[nodiscard]] const std::string& path() const { return path_; }

    // ファイルの内容（先頭の BOM は取り除いてある）。
    [[nodiscard]] std::string_view text() const { return text_; }

    [[nodiscard]] std::uint32_t size() const { return static_cast<std::uint32_t>(text_.size()); }

    // 行の数。最後の改行の後にも（空の）行が1つあると数える。空のファイルは 1 行。
    [[nodiscard]] std::uint32_t line_count() const {
        return static_cast<std::uint32_t>(line_starts_.size());
    }

    // offset（0 以上 size() 以下）の行・列。
    // offset がマルチバイト文字の途中を指すときは、その文字の位置を返す。
    [[nodiscard]] LineColumn line_column(std::uint32_t offset) const;

    // line 行目（1 以上 line_count() 以下）の内容。行末の "\n" / "\r\n" は含まない。
    [[nodiscard]] std::string_view line_text(std::uint32_t line) const;

    // line 行目（1 以上 line_count() 以下）の先頭のオフセット。
    [[nodiscard]] std::uint32_t line_start(std::uint32_t line) const;

private:
    FileId id_;
    std::string path_;
    std::string text_;
    // 各行の先頭のオフセット。line_starts_[0] は常に 0。
    std::vector<std::uint32_t> line_starts_;
};

// ファイルを読み込めなかった理由。
struct LoadError {
    enum class Kind : std::uint8_t {
        CannotOpen,  // 開けない（存在しない、権限がない、ディレクトリである等）
        ReadFailed,  // 読み込みの途中で失敗した
        TooLarge,    // kMaxFileSize より大きい
        InvalidUtf8, // UTF-8 として正しくない
    };

    Kind kind;
    // 人が読むための説明（パスを含む）。
    std::string message;
};

// ソースファイルをまとめて持つ。登録したファイルは SourceManager が破棄されるまで
// 同じアドレスにあり続けるので、SourceFile への参照や text() の string_view を持ち続けてよい。
class SourceManager {
public:
    // オフセットを 32 ビットで持つので、ファイルの大きさはこれ以下に制限する。
    static constexpr std::uint32_t kMaxFileSize = UINT32_MAX - 1;

    // path のファイルを読み込んで登録する。
    [[nodiscard]] std::expected<FileId, LoadError> load_file(const std::string& path);

    // 文字列をファイルとして登録する（テストや標準入力から読むときに使う）。
    // path はエラーメッセージに表示する名前。text の検査は load_file() と同じ。
    [[nodiscard]] std::expected<FileId, LoadError> add_file(std::string path, std::string text);

    // 登録済みのファイル。id はこの SourceManager が返したものであること
    // （そうでなければプログラムを異常終了する）。
    [[nodiscard]] const SourceFile& file(FileId id) const;

    [[nodiscard]] std::size_t file_count() const { return files_.size(); }

private:
    std::vector<std::unique_ptr<SourceFile>> files_;
};

// text が UTF-8 として正しくなければ、最初の不正なバイト列の先頭のオフセットを返す。
// サロゲート（U+D800〜U+DFFF）、U+10FFFF より大きい値、冗長な表現は不正とする。
[[nodiscard]] std::expected<void, std::size_t> validate_utf8(std::string_view text);

} // namespace kirsch::source
