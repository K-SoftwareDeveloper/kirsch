#include "driver/vcpkg.hpp"

#include "driver/deps.hpp"
#include "driver/toolchain.hpp"
#include "i18n/i18n.hpp"
#include "platform/platform.hpp"

#include <cstdio>
#include <filesystem>
#include <format>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace kirsch::driver {

namespace {

using diag::Code;
using diag::Diagnostic;

constexpr std::string_view kVcpkgRepository = "https://github.com/microsoft/vcpkg.git";

Diagnostic vcpkg_failed(std::string message) {
    return Diagnostic::error(Code::CppDependencyFailed, std::move(message));
}

// 時間のかかる処理の前に、何をしているかを標準エラー出力に書く。
void progress(std::string_view message) {
    const std::string line = std::format("{}\n", message);
    std::fputs(line.c_str(), stderr);
    std::fflush(stderr);
}

// JSON の文字列リテラル。
std::string json_string(std::string_view text) {
    std::string out = "\"";
    for (const char c : text) {
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (static_cast<unsigned char>(c) < 0x20) {
            out += std::format("\\u{:04x}", static_cast<unsigned>(c));
        } else {
            out += c;
        }
    }
    out += '"';
    return out;
}

// コマンドを実行する。失敗したら message と、コマンドとその出力の E0020。
std::expected<std::string, Diagnostic> run(const std::vector<std::string>& args,
                                           std::string message) {
    auto result = run_command(args);
    if (!result) {
        return std::unexpected{vcpkg_failed(std::move(message)).note(std::move(result.error()))};
    }
    if (result->status != 0) {
        std::string command;
        for (const std::string& arg : args) {
            command += command.empty() ? "" : " ";
            command += arg;
        }
        return std::unexpected{
            vcpkg_failed(std::move(message))
                .note(i18n::format("実行したコマンド: {}\n{}", command, result->output))};
    }
    return std::move(result->output);
}

std::optional<std::string> read_file(const std::filesystem::path& path) {
    const std::ifstream in{path, std::ios::binary};
    if (!in) {
        return std::nullopt;
    }
    std::ostringstream text;
    text << in.rdbuf();
    return std::move(text).str();
}

std::string trim(std::string text) {
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' ')) {
        text.pop_back();
    }
    return text;
}

// root が vcpkg のディレクトリ（ツールチェーンファイルがある）なら true。
bool is_vcpkg_root(const std::filesystem::path& root) {
    std::error_code ec;
    return std::filesystem::is_regular_file(root / "scripts" / "buildsystems" / "vcpkg.cmake", ec);
}

} // namespace

std::optional<std::filesystem::path> vcpkg_root() {
    if (const std::optional<std::string> root = env_value("VCPKG_ROOT")) {
        return std::filesystem::path{*root};
    }
    if (const std::optional<std::filesystem::path> home = platform::home_dir()) {
        return *home / ".kirsch" / "vcpkg";
    }
    return std::nullopt;
}

std::string vcpkg_manifest_json(const std::vector<CppDependency>& dependencies,
                                std::string_view baseline) {
    std::string text = "{\n  \"dependencies\": [";
    bool first = true;
    for (const CppDependency& dep : dependencies) {
        text += first ? "\n    " : ",\n    ";
        first = false;
        const bool versioned = !dep.version.empty() && dep.version != "*";
        if (!versioned && dep.features.empty()) {
            text += json_string(dep.name);
            continue;
        }
        text += std::format("{{ \"name\": {}", json_string(dep.name));
        if (versioned) {
            text += std::format(", \"version>=\": {}", json_string(dep.version));
        }
        if (!dep.features.empty()) {
            text += ", \"features\": [";
            for (std::size_t i = 0; i < dep.features.size(); ++i) {
                text += i == 0 ? "" : ", ";
                text += json_string(dep.features.at(i));
            }
            text += ']';
        }
        text += " }";
    }
    text += std::format("\n  ],\n  \"builtin-baseline\": {}\n}}\n", json_string(baseline));
    return text;
}

std::expected<std::optional<VcpkgSetup>, diag::Diagnostic>
prepare_vcpkg(const std::filesystem::path& project_root, const Manifest& manifest) {
    if (manifest.cpp_dependencies.empty()) {
        return std::nullopt;
    }
    const bool from_env = env_value("VCPKG_ROOT").has_value();
    const std::optional<std::filesystem::path> found = vcpkg_root();
    if (!found) {
        return std::unexpected{vcpkg_failed(i18n::tr("vcpkg の置き場所を決められない"))
                                   .note(i18n::tr("環境変数 HOME も VCPKG_ROOT も設定されていない"))
                                   .help(i18n::tr("VCPKG_ROOT に vcpkg のディレクトリを設定する"))};
    }
    const std::filesystem::path root = std::filesystem::absolute(*found);
    const std::optional<std::filesystem::path> git = find_in_path("git");
    if (!git) {
        return std::unexpected{
            vcpkg_failed(i18n::tr("git が見つからない（vcpkg でライブラリを用意するのに使う）"))
                .help(i18n::tr("git をインストールする"))};
    }

    std::error_code ec;
    if (!is_vcpkg_root(root)) {
        if (from_env) {
            return std::unexpected{
                vcpkg_failed(
                    i18n::format("VCPKG_ROOT（{}）が vcpkg のディレクトリではない", root.string()))
                    .note(i18n::tr("scripts/buildsystems/vcpkg.cmake がない"))};
        }
        if (std::filesystem::exists(root, ec)) {
            return std::unexpected{
                vcpkg_failed(i18n::format("{} が vcpkg のディレクトリではない", root.string()))
                    .help(i18n::tr("このディレクトリを消すと、次のビルドで vcpkg を取得し直す"))};
        }
        progress(i18n::format("vcpkg を取得している（{}）", root.string()));
        std::filesystem::create_directories(root.parent_path(), ec);
        if (auto cloned = run(
                {
                    git->string(),
                    "clone",
                    "--quiet",
                    std::string{kVcpkgRepository},
                    root.string(),
                },
                i18n::tr("vcpkg を取得できない"));
            !cloned) {
            return std::unexpected{std::move(cloned.error())};
        }
    }
    if (!std::filesystem::is_regular_file(
            root / ("vcpkg" + std::string{platform::kExecutableSuffix}), ec)) {
        progress(i18n::tr("vcpkg を準備している（bootstrap-vcpkg.sh）"));
        // Windows では bootstrap-vcpkg.bat を cmd で走らせる
        const std::vector<std::string> bootstrap =
            platform::kOs == platform::Os::Windows
                ? std::vector<std::string>{"cmd", "/c", (root / "bootstrap-vcpkg.bat").string(),
                                           "-disableMetrics"}
                : std::vector<std::string>{(root / "bootstrap-vcpkg.sh").string(),
                                           "-disableMetrics"};
        if (auto bootstrapped =
                run(bootstrap, i18n::tr("vcpkg を準備できない（bootstrap-vcpkg.sh が失敗した）"));
            !bootstrapped) {
            return std::unexpected{std::move(bootstrapped.error())};
        }
    }

    // ベースライン: kirsch.lock にあればそれを、なければ vcpkg の先頭のコミットを使って書く
    auto locked = locked_vcpkg_baseline(project_root);
    if (!locked) {
        return std::unexpected{std::move(locked.error())};
    }
    std::string baseline = std::move(*locked);
    if (baseline.empty()) {
        auto head = run({git->string(), "-C", root.string(), "rev-parse", "HEAD"},
                        i18n::tr("vcpkg のコミットを調べられない"));
        if (!head) {
            return std::unexpected{std::move(head.error())};
        }
        baseline = trim(std::move(*head));
        if (auto written = lock_vcpkg_baseline(project_root, baseline); !written) {
            return std::unexpected{std::move(written.error())};
        }
    } else {
        const auto has_commit = [&] {
            const auto result = run_command(
                {git->string(), "-C", root.string(), "cat-file", "-e", baseline + "^{commit}"});
            return result && result->status == 0;
        };
        if (!has_commit()) {
            progress(i18n::tr("vcpkg を更新している（kirsch.lock のベースラインを取得する）"));
            const auto fetched = run_command({
                git->string(),
                "-C",
                root.string(),
                "fetch",
                "--quiet",
                std::string{kVcpkgRepository},
            });
            if (!fetched || fetched->status != 0 || !has_commit()) {
                return std::unexpected{
                    vcpkg_failed(i18n::format("kirsch.lock の vcpkg のベースライン {} が、vcpkg"
                                              "（{}）にない",
                                              baseline, root.string()))
                        .help(i18n::tr(
                            "kirsch.lock の [cpp] を消すと、手元の vcpkg のコミットで決め直す"))};
            }
        }
    }

    VcpkgSetup setup;
    setup.root = root;
    setup.baseline = baseline;
    for (const CppDependency& dep : manifest.cpp_dependencies) {
        if (!std::filesystem::is_directory(root / "ports" / dep.name, ec)) {
            return std::unexpected{
                vcpkg_failed(i18n::format("vcpkg にライブラリ `{}` がない", dep.name))
                    .note(i18n::tr("kirsch.toml の [cpp.dependencies] に書いた名前"))
                    .help(i18n::tr("ライブラリの名前は https://vcpkg.io/en/packages で探せる"))};
        }
        setup.ports.push_back(dep.name);
    }
    setup.manifest_json = vcpkg_manifest_json(manifest.cpp_dependencies, baseline);
    return setup;
}

std::optional<std::string> vcpkg_port_version(const std::filesystem::path& root,
                                              std::string_view revision, std::string_view port) {
    std::optional<std::string> text;
    if (revision.empty()) {
        text = read_file(root / "versions" / "baseline.json");
    } else if (const std::optional<std::filesystem::path> git = find_in_path("git")) {
        const auto result = run_command({
            git->string(),
            "-C",
            root.string(),
            "show",
            std::format("{}:versions/baseline.json", revision),
        });
        if (result && result->status == 0) {
            text = result->output;
        }
    }
    if (!text) {
        return std::nullopt;
    }
    // versions/baseline.json: { "default": { "<名前>": { "baseline": "<版>", ... }, ... } }
    const std::size_t entry = text->find(std::format("{}: {{", json_string(port)));
    if (entry == std::string::npos) {
        return std::nullopt;
    }
    constexpr std::string_view kKey = R"("baseline": ")";
    const std::size_t key = text->find(kKey, entry);
    const std::size_t close = text->find('}', entry);
    if (key == std::string::npos || key > close) {
        return std::nullopt;
    }
    const std::size_t begin = key + kKey.size();
    const std::size_t end = text->find('"', begin);
    if (end == std::string::npos) {
        return std::nullopt;
    }
    return text->substr(begin, end - begin);
}

} // namespace kirsch::driver
