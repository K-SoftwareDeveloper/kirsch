#include "source/source_manager.hpp"

#include "i18n/i18n.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <iterator>
#include <system_error>
#include <utility>

namespace kirsch::source {

namespace {

constexpr std::string_view kUtf8Bom = "\xEF\xBB\xBF";

// UTF-8 の後続バイト（10xxxxxx）か。
bool is_continuation_byte(char c) {
    return (static_cast<unsigned char>(c) & 0xC0U) == 0x80U;
}

// text に含まれるコードポイントの数。
std::uint32_t count_code_points(std::string_view text) {
    return static_cast<std::uint32_t>(
        std::ranges::count_if(text, [](char c) { return !is_continuation_byte(c); }));
}

std::vector<std::uint32_t> compute_line_starts(std::string_view text) {
    std::vector<std::uint32_t> starts{0};
    for (std::size_t pos = text.find('\n'); pos != std::string_view::npos;
         pos = text.find('\n', pos + 1)) {
        starts.push_back(static_cast<std::uint32_t>(pos + 1));
    }
    return starts;
}

std::string errno_message(int error) {
    return std::generic_category().message(error);
}

// fclose を呼ぶ unique_ptr。
struct FileCloser {
    void operator()(std::FILE* file) const { static_cast<void>(std::fclose(file)); }
};

using FilePtr = std::unique_ptr<std::FILE, FileCloser>;

std::expected<std::string, LoadError> read_whole_file(const std::string& path) {
    errno = 0;
    const FilePtr file{std::fopen(path.c_str(), "rb")};
    if (!file) {
        return std::unexpected{LoadError{
            .kind = LoadError::Kind::CannotOpen,
            .message = i18n::format("ファイルを開けない: {}: {}", path, errno_message(errno)),
        }};
    }

    std::string contents;
    std::array<char, std::size_t{64} * 1024> buffer{};
    std::size_t n = 0;
    do {
        n = std::fread(buffer.data(), 1, buffer.size(), file.get());
        if (contents.size() + n > SourceManager::kMaxFileSize) {
            return std::unexpected{LoadError{
                .kind = LoadError::Kind::TooLarge,
                .message = i18n::format("ファイルが大きすぎる（{} バイトまで）: {}",
                                        SourceManager::kMaxFileSize, path),
            }};
        }
        contents.append(buffer.data(), n);
        // 読めた量が buffer より少なければ、終わりに達したか失敗した
    } while (n == buffer.size() && std::feof(file.get()) == 0 && std::ferror(file.get()) == 0);
    if (std::ferror(file.get()) != 0) {
        // ディレクトリは fopen には成功し、fread で EISDIR になる
        const int error = errno;
        const LoadError::Kind kind =
            error == EISDIR ? LoadError::Kind::CannotOpen : LoadError::Kind::ReadFailed;
        return std::unexpected{LoadError{
            .kind = kind,
            .message = i18n::format("ファイルを読めない: {}: {}", path, errno_message(error)),
        }};
    }
    return contents;
}

} // namespace

// ---------------------------------------------------------------------------
// SourceFile
// ---------------------------------------------------------------------------

SourceFile::SourceFile(FileId id, std::string path, std::string text)
    : id_{id}, path_{std::move(path)}, text_{std::move(text)},
      line_starts_{compute_line_starts(text_)} {}

LineColumn SourceFile::line_column(std::uint32_t offset) const {
    if (offset > size()) {
        std::abort(); // 前提条件の違反（下の substr は範囲外でも黙って切り詰めてしまう）
    }
    // offset 以下で最大の行頭を探す
    const auto it = std::ranges::upper_bound(line_starts_, offset);
    const auto line_index = static_cast<std::size_t>(std::distance(line_starts_.begin(), it) - 1);
    const std::uint32_t start = line_starts_.at(line_index);
    const std::string_view before = std::string_view{text_}.substr(start, offset - start);
    return {
        .line = static_cast<std::uint32_t>(line_index + 1),
        .column = count_code_points(before) + 1,
    };
}

std::string_view SourceFile::line_text(std::uint32_t line) const {
    const std::uint32_t start = line_start(line);
    if (line == line_count()) {
        return std::string_view{text_}.substr(start); // 最終行には改行がない
    }
    std::uint32_t end = line_starts_.at(line) - 1; // '\n' の位置
    if (end > start && text_.at(end - 1) == '\r') {
        --end;
    }
    return std::string_view{text_}.substr(start, end - start);
}

std::uint32_t SourceFile::line_start(std::uint32_t line) const {
    return line_starts_.at(line - 1);
}

// ---------------------------------------------------------------------------
// SourceManager
// ---------------------------------------------------------------------------

std::expected<FileId, LoadError> SourceManager::load_file(const std::string& path) {
    auto text = read_whole_file(path);
    if (!text) {
        return std::unexpected{std::move(text).error()};
    }
    return add_file(path, *std::move(text));
}

std::expected<FileId, LoadError> SourceManager::add_file(std::string path, std::string text) {
    if (text.size() > kMaxFileSize) {
        return std::unexpected{LoadError{
            .kind = LoadError::Kind::TooLarge,
            .message =
                i18n::format("ファイルが大きすぎる（{} バイトまで）: {}", kMaxFileSize, path),
        }};
    }
    if (text.starts_with(kUtf8Bom)) {
        text.erase(0, kUtf8Bom.size());
    }

    const auto id = static_cast<FileId>(files_.size());
    if (const auto valid = validate_utf8(text); !valid) {
        // 不正なバイトの手前までは正しい UTF-8 なので、行・列を計算できる
        const auto bad_offset = static_cast<std::uint32_t>(valid.error());
        const SourceFile partial{id, path, text.substr(0, bad_offset)};
        const LineColumn pos = partial.line_column(bad_offset);
        return std::unexpected{LoadError{
            .kind = LoadError::Kind::InvalidUtf8,
            .message = i18n::format("UTF-8 として正しくないバイト 0x{:02X} がある: {}:{}:{}",
                                    static_cast<unsigned char>(text.at(bad_offset)), path, pos.line,
                                    pos.column),
        }};
    }

    files_.push_back(std::make_unique<SourceFile>(id, std::move(path), std::move(text)));
    return id;
}

const SourceFile& SourceManager::file(FileId id) const {
    return *files_.at(static_cast<std::size_t>(id));
}

// ---------------------------------------------------------------------------
// UTF-8
// ---------------------------------------------------------------------------

std::expected<void, std::size_t> validate_utf8(std::string_view text) {
    std::size_t i = 0;
    while (i < text.size()) {
        const auto lead = static_cast<unsigned char>(text.at(i));
        if (lead < 0x80U) {
            ++i;
            continue;
        }

        // 先頭バイトから、後続バイトの数と、2 バイト目に許される範囲を決める
        // （冗長な表現・サロゲート・U+10FFFF 超を弾くため。RFC 3629 の表のとおり）
        std::size_t length = 0;
        unsigned char second_min = 0x80U;
        unsigned char second_max = 0xBFU;
        if (lead >= 0xC2U && lead <= 0xDFU) {
            length = 2;
        } else if (lead >= 0xE0U && lead <= 0xEFU) {
            length = 3;
            if (lead == 0xE0U) {
                second_min = 0xA0U;
            } else if (lead == 0xEDU) {
                second_max = 0x9FU;
            }
        } else if (lead >= 0xF0U && lead <= 0xF4U) {
            length = 4;
            if (lead == 0xF0U) {
                second_min = 0x90U;
            } else if (lead == 0xF4U) {
                second_max = 0x8FU;
            }
        } else {
            return std::unexpected{i};
        }

        for (std::size_t k = 1; k < length; ++k) {
            if (i + k >= text.size()) {
                return std::unexpected{i};
            }
            const auto c = static_cast<unsigned char>(text.at(i + k));
            const unsigned char min = k == 1 ? second_min : 0x80U;
            const unsigned char max = k == 1 ? second_max : 0xBFU;
            if (c < min || c > max) {
                return std::unexpected{i};
            }
        }
        i += length;
    }
    return {};
}

} // namespace kirsch::source
