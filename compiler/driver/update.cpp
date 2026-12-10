#include "driver/update.hpp"

#include "i18n/i18n.hpp"

#include <kirsch/version.hpp>

#include <reproc++/reproc.hpp>

#include <cstdio>
#include <expected>
#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace kirsch::driver {

namespace {

// reproc は、シグナルで止まったプロセスの終了状態を 255 + シグナル番号で返す
constexpr int kReprocSignalOffset = 255;
constexpr int kSignalExitBase = 128;

diag::Diagnostic update_failed(std::string message) {
    return diag::Diagnostic::error(diag::Code::UpdateFailed, std::move(message));
}

std::optional<std::filesystem::path> executable_path() {
    std::error_code ec;
    std::filesystem::path self = std::filesystem::read_symlink("/proc/self/exe", ec);
    if (ec) {
        return std::nullopt;
    }
    return self;
}

struct Script {
    std::filesystem::path path;
    // インストールした場所（<prefix>/bin/kirsch の <prefix>）。ソースツリーのスクリプトなら空
    std::filesystem::path prefix;
};

std::optional<Script> find_script() {
    std::error_code ec;
    if (const std::optional<std::filesystem::path> self = executable_path()) {
        const std::filesystem::path prefix = self->parent_path().parent_path();
        const std::filesystem::path installed = prefix / "share" / "kirsch" / "install.sh";
        if (std::filesystem::is_regular_file(installed, ec)) {
            return Script{.path = installed, .prefix = prefix};
        }
    }
    const std::filesystem::path source_tree{KIRSCH_SOURCE_INSTALL_SCRIPT};
    if (std::filesystem::is_regular_file(source_tree, ec)) {
        return Script{.path = source_tree, .prefix = {}};
    }
    return std::nullopt;
}

} // namespace

std::expected<int, diag::Diagnostic> run_update(const UpdateRequest& request) {
    const std::optional<Script> script = find_script();
    if (!script) {
        return std::unexpected{
            update_failed(i18n::tr("更新のスクリプト（install.sh）が見つからない"))
                .note(i18n::tr("kirsch の実行ファイルから見た ../share/kirsch/install.sh がない"))
                .help(i18n::tr(
                    "install.sh で kirsch を入れ直す（docs/guide/getting-started.md §1）"))};
    }
    if (script->prefix.empty() && !request.check) {
        return std::unexpected{
            update_failed(i18n::tr("インストールしていない kirsch は更新できない"))
                .note(i18n::tr("この kirsch はビルドしたディレクトリから動いている"))
                .help(i18n::tr(
                    "ソースツリーでは git pull してビルドし直す（`--check` で更新があるかは"
                    "調べられる）"))};
    }

    std::vector<std::string> command{
        "sh", script->path.string(), "--update", "--current", std::string{version},
    };
    if (!script->prefix.empty()) {
        command.insert(command.end(), {"--prefix", script->prefix.string()});
    }
    if (request.check) {
        command.emplace_back("--check");
    }
    if (request.yes) {
        command.emplace_back("--yes");
    }
    if (request.force) {
        command.emplace_back("--force");
    }
    if (!request.version.empty()) {
        command.insert(command.end(), {"--version", request.version});
    }

    std::fflush(stdout);
    std::fflush(stderr);
    reproc::process process;
    reproc::options options;
    options.redirect.parent = true;
    if (const std::error_code ec = process.start(command, options)) {
        return std::unexpected{
            update_failed(i18n::tr("更新のスクリプトを始められない"))
                .note(std::format("{}: {}", script->path.string(), ec.message()))};
    }
    const auto [status, ec] = process.wait(reproc::infinite);
    if (ec) {
        return std::unexpected{
            update_failed(i18n::tr("更新のスクリプトの終了を待てない")).note(ec.message())};
    }
    if (status > kReprocSignalOffset) {
        return kSignalExitBase + (status - kReprocSignalOffset);
    }
    return status;
}

} // namespace kirsch::driver
