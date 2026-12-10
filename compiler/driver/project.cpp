#include "driver/project.hpp"

#include "driver/manifest.hpp"
#include "i18n/i18n.hpp"
#include "source/source_manager.hpp"

#include <format>
#include <fstream>
#include <string>
#include <system_error>

namespace kirsch::driver {

namespace {

using diag::Code;
using diag::Diagnostic;

Diagnostic cannot_create(const std::filesystem::path& dir, std::string reason) {
    return Diagnostic::error(Code::CannotCreateProject,
                             i18n::format("プロジェクト {} を作れない", dir.string()))
        .note(std::move(reason));
}

std::expected<void, Diagnostic> write(const std::filesystem::path& path, std::string_view text) {
    std::ofstream out{path, std::ios::binary | std::ios::trunc};
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    out.close();
    if (!out) {
        return std::unexpected{Diagnostic::error(Code::CannotWriteFile,
                                                 i18n::format("{} を書き込めない", path.string()))};
    }
    return {};
}

} // namespace

std::expected<void, Diagnostic> create_project(const std::filesystem::path& dir,
                                               std::string_view name) {
    if (!is_valid_package_name(name)) {
        return std::unexpected{
            cannot_create(dir, i18n::format("パッケージの名前 `{}` は使えない", name))
                .help(i18n::tr("英小文字・数字・`_` だけで書き、英小文字で始める（予約語と `std` "
                               "は使えない）"))};
    }
    std::error_code ec;
    if (std::filesystem::exists(dir, ec)) {
        if (!std::filesystem::is_directory(dir, ec)) {
            return std::unexpected{cannot_create(dir, i18n::tr("同じ名前のファイルがある"))};
        }
        if (!std::filesystem::is_empty(dir, ec)) {
            return std::unexpected{cannot_create(dir, i18n::tr("ディレクトリが空でない"))};
        }
    }
    std::filesystem::create_directories(dir / "src", ec);
    if (ec) {
        return std::unexpected{cannot_create(dir, ec.message())};
    }
    const std::string manifest =
        std::format("[package]\nname = \"{}\"\nversion = \"0.1.0\"\n\n[dependencies]\n", name);
    if (auto r = write(dir / "kirsch.toml", manifest); !r) {
        return r;
    }
    if (auto r = write(dir / ".gitignore", "/target/\n"); !r) {
        return r;
    }
    return write(dir / "src" / kirsch::source::kMainFile,
                 "void main() {\n    println(\"Hello, world!\");\n}\n");
}

} // namespace kirsch::driver
