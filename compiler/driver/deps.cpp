#include "driver/deps.hpp"

#include "driver/toolchain.hpp"
#include "i18n/i18n.hpp"

#include <toml++/toml.hpp>

#include <cstddef>
#include <format>
#include <fstream>
#include <map>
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

constexpr int kLockfileVersion = 1;

std::optional<std::string> read_file(const std::filesystem::path& path) {
    const std::ifstream in{path, std::ios::binary};
    if (!in) {
        return std::nullopt;
    }
    std::ostringstream text;
    text << in.rdbuf();
    return std::move(text).str();
}

bool write_file(const std::filesystem::path& path, std::string_view contents) {
    std::ofstream out{path, std::ios::binary | std::ios::trunc};
    out.write(contents.data(), static_cast<std::streamsize>(contents.size()));
    out.close();
    return static_cast<bool>(out);
}

// TOML の基本文字列にする。
std::string toml_string(std::string_view text) {
    std::string out = "\"";
    for (const char c : text) {
        switch (c) {
            case '"':
                out += "\\\"";
                break;
            case '\\':
                out += "\\\\";
                break;
            case '\n':
                out += "\\n";
                break;
            case '\t':
                out += "\\t";
                break;
            default:
                out += c;
        }
    }
    out += '"';
    return out;
}

// 取り出す版の説明（`tag v1.0` など）。
std::string describe_ref(const Dependency& dep) {
    if (!dep.rev.empty()) {
        return std::format("rev {}", dep.rev);
    }
    if (!dep.tag.empty()) {
        return std::format("tag {}", dep.tag);
    }
    if (!dep.branch.empty()) {
        return std::format("branch {}", dep.branch);
    }
    return i18n::tr("既定のブランチ");
}

class Resolver {
public:
    Resolver(const std::filesystem::path& root, source::SourceManager& sources,
             diag::DiagnosticEngine& diagnostics)
        : root_(root), sources_(sources), diagnostics_(diagnostics) {}

    std::optional<std::vector<Package>> run(const Manifest& manifest) {
        const std::filesystem::path lock_path = root_ / "kirsch.lock";
        const std::optional<std::string> old_lock = read_file(lock_path);
        if (old_lock) {
            const auto id = sources_.add_file(lock_path.string(), *old_lock);
            if (!id) {
                diagnostics_.report(diag::load_error_diagnostic(id.error()));
                return std::nullopt;
            }
            std::optional<Lockfile> lock = parse_lockfile(sources_.file(*id), diagnostics_);
            if (!lock) {
                return std::nullopt;
            }
            old_lock_ = std::move(*lock);
        }

        packages_.push_back({.name = manifest.name, .src_dir = root_ / "src", .dependencies = {}});
        sources_of_.emplace(manifest.name, i18n::tr("（このプロジェクト）"));
        // パッケージを足しながら先頭から順に、その依存を用意する
        std::vector<std::pair<Manifest, std::filesystem::path>> queue;
        queue.emplace_back(manifest, root_);
        for (std::size_t i = 0; i < queue.size(); ++i) {
            for (const Dependency& dep : queue.at(i).first.dependencies) {
                std::optional<std::size_t> index = add(dep, queue.at(i).second, queue);
                if (!index) {
                    return std::nullopt;
                }
                packages_.at(i).dependencies.emplace(dep.name, *index);
            }
        }

        // kirsch.lock を書き換える（git の依存がなく、kirsch.lock もなければ作らない）。vcpkg の
        // ベースラインはここでは決めないので、そのまま残す
        new_lock_.vcpkg_baseline = old_lock_.vcpkg_baseline;
        if (!new_lock_.packages.empty() || old_lock) {
            const std::string text = format_lockfile(new_lock_);
            if (old_lock != text && !write_file(lock_path, text)) {
                diagnostics_.report(Diagnostic::error(
                    Code::CannotWriteFile, i18n::format("{} を書き込めない", lock_path.string())));
                return std::nullopt;
            }
        }
        return std::move(packages_);
    }

private:
    // Resolver は resolve_packages() の間だけ使う短命なオブジェクト
    // NOLINTBEGIN(cppcoreguidelines-avoid-const-or-ref-data-members)
    const std::filesystem::path& root_;
    source::SourceManager& sources_;
    diag::DiagnosticEngine& diagnostics_;
    // NOLINTEND(cppcoreguidelines-avoid-const-or-ref-data-members)

    std::vector<Package> packages_;
    // パッケージの名前 → 取得元（git の URL と版、またはディレクトリ）。同じ名前のパッケージを
    // 違う取得元から使っていないか調べる
    std::map<std::string, std::string> sources_of_;
    std::map<std::string, std::size_t> index_of_;
    Lockfile old_lock_;
    Lockfile new_lock_;

    void fail(const Dependency& dep, std::string message, std::string note = {}) {
        auto d = Diagnostic::error(Code::DependencyFailed, std::move(message)).primary(dep.span);
        if (!note.empty()) {
            d.note(std::move(note));
        }
        diagnostics_.report(std::move(d));
    }

    // 依存 dep（manifest_dir の kirsch.toml に書いたもの）を用意して、packages_ の添字を返す。
    std::optional<std::size_t> add(const Dependency& dep, const std::filesystem::path& manifest_dir,
                                   std::vector<std::pair<Manifest, std::filesystem::path>>& queue) {
        if (dep.git.empty() && dep.path.empty()) {
            fail(dep,
                 i18n::format("依存 `{}` はバージョンだけでは取得できない（パッケージの置き場所が"
                              "まだない）",
                              dep.name),
                 i18n::tr("`{ git = \"URL\" }` か `{ path = \"ディレクトリ\" }` で取得元を書く"));
            return std::nullopt;
        }
        std::error_code ec;
        std::string source;
        if (!dep.git.empty()) {
            source = i18n::format("git {}（{}）", dep.git, describe_ref(dep));
        } else {
            source = std::filesystem::weakly_canonical(manifest_dir / dep.path, ec).string();
        }
        if (const auto known = sources_of_.find(dep.name); known != sources_of_.end()) {
            if (known->second != source) {
                fail(dep, i18n::format("パッケージ `{}` を 2 つの取得元から使っている", dep.name),
                     i18n::format("取得元: {} と {}", known->second, source));
                return std::nullopt;
            }
            return index_of_.at(dep.name);
        }

        std::filesystem::path dir;
        if (!dep.git.empty()) {
            std::optional<std::filesystem::path> fetched = fetch_git(dep);
            if (!fetched) {
                return std::nullopt;
            }
            dir = std::move(*fetched);
        } else {
            dir = source;
            if (!std::filesystem::is_directory(dir, ec)) {
                fail(dep, i18n::format("依存 `{}` のディレクトリ {} がない", dep.name, source));
                return std::nullopt;
            }
        }

        std::optional<Manifest> manifest =
            load_manifest(dir / "kirsch.toml", sources_, diagnostics_);
        if (!manifest) {
            fail(dep, i18n::format("依存 `{}` の kirsch.toml を読めない", dep.name),
                 i18n::format("{} に kirsch.toml がいる", dir.string()));
            return std::nullopt;
        }
        if (manifest->name != dep.name) {
            fail(dep,
                 i18n::format("依存 `{}` のパッケージの名前が `{}` になっている", dep.name,
                              manifest->name),
                 i18n::tr(
                     "依存に付ける名前は、そのパッケージの kirsch.toml の `name` と同じにする"));
            return std::nullopt;
        }
        const std::size_t index = packages_.size();
        packages_.push_back({.name = dep.name, .src_dir = dir / "src", .dependencies = {}});
        sources_of_.emplace(dep.name, source);
        index_of_.emplace(dep.name, index);
        queue.emplace_back(std::move(*manifest), dir);
        return index;
    }

    // git に渡す環境変数。認証を尋ねて止まらないようにし、使える転送のしかた（プロトコル）を
    // 決まったものに絞る（`ext::` のように、URL でコマンドを実行できるものを使わせない）。
    static std::vector<std::pair<std::string, std::string>> git_environment() {
        return {
            {"GIT_TERMINAL_PROMPT", "0"},
            {"GIT_ALLOW_PROTOCOL", "https:http:ssh:git:file"},
        };
    }

    // git を実行する。失敗したら dep のエラーを報告して nullopt。
    std::optional<std::string> git(const Dependency& dep, std::vector<std::string> args,
                                   std::string_view what) {
        const std::optional<std::filesystem::path> program = find_in_path("git");
        if (!program) {
            fail(dep,
                 i18n::format("依存 `{}` を取得するのに git がいるが、見つからない", dep.name));
            return std::nullopt;
        }
        args.insert(args.begin(), program->string());
        const auto result = run_command(args, git_environment());
        if (!result) {
            fail(dep, i18n::format("依存 `{}` の{}に失敗した", dep.name, what), result.error());
            return std::nullopt;
        }
        if (result->status != 0) {
            std::string command;
            for (const std::string& arg : args) {
                command += command.empty() ? "" : " ";
                command += arg;
            }
            fail(dep, i18n::format("依存 `{}` の{}に失敗した", dep.name, what),
                 i18n::format("実行したコマンド: {}\n{}", command, result->output));
            return std::nullopt;
        }
        std::string out = result->output;
        while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) {
            out.pop_back();
        }
        return out;
    }

    std::optional<std::filesystem::path> fetch_git(const Dependency& dep) {
        const std::filesystem::path deps = root_ / "target" / "deps";
        std::filesystem::path dir = deps / dep.name;
        const std::filesystem::path stamp = deps / (dep.name + ".commit");
        std::error_code ec;

        // kirsch.lock に同じ取得元のコミットがあれば、それを使う
        std::string commit;
        for (const LockedPackage& locked : old_lock_.packages) {
            if (locked.name == dep.name && locked.git == dep.git && locked.rev == dep.rev &&
                locked.tag == dep.tag && locked.branch == dep.branch) {
                commit = locked.commit;
            }
        }
        // kirsch.toml を読むときにも確かめているが、git に渡す前にもう一度確かめる
        for (const std::string* value : {&dep.git, &dep.rev, &dep.tag, &dep.branch}) {
            if (!value->empty() && !is_safe_git_argument(*value)) {
                fail(dep, i18n::format("依存 `{}` の取得元に使えない値がある（`{}`）", dep.name,
                                       *value));
                return std::nullopt;
            }
        }
        const bool cloned = std::filesystem::exists(dir / ".git", ec);
        if (!commit.empty() && cloned && read_file(stamp) == commit) {
            lock(dep, commit);
            return dir; // 取り出し済み
        }

        bool fetched = false;
        if (!cloned) {
            std::filesystem::remove_all(dir, ec);
            std::filesystem::create_directories(deps, ec);
            if (!git(dep, {"clone", "--quiet", "--", dep.git, dir.string()},
                     i18n::tr("取得（git clone）"))) {
                std::filesystem::remove_all(dir, ec);
                return std::nullopt;
            }
            fetched = true;
        }
        const auto fetch = [&] -> bool {
            if (fetched) {
                return true;
            }
            fetched = true;
            return git(dep, {"-C", dir.string(), "fetch", "--quiet", "--tags", "origin"},
                       i18n::tr("取得（git fetch）"))
                .has_value();
        };

        if (commit.empty()) {
            // コミットを決める
            if (!fetch()) {
                return std::nullopt;
            }
            std::string ref = "refs/remotes/origin/HEAD";
            if (!dep.rev.empty()) {
                ref = dep.rev;
            } else if (!dep.tag.empty()) {
                ref = "refs/tags/" + dep.tag;
            } else if (!dep.branch.empty()) {
                ref = "refs/remotes/origin/" + dep.branch;
            }
            // `^0` はコミットを指す（`^{commit}` と同じ。Windows の MSYS2 の git は引数の `{...}`
            // を 展開してしまうので使わない）
            std::optional<std::string> resolved =
                git(dep, {"-C", dir.string(), "rev-parse", "--verify", ref + "^0"},
                    i18n::format("{} を探すの", describe_ref(dep)));
            if (!resolved) {
                return std::nullopt;
            }
            commit = std::move(*resolved);
        } else if (!run_quiet({"-C", dir.string(), "cat-file", "-e", commit + "^0"}) && !fetch()) {
            // kirsch.lock のコミットが手元になく、取得もできなかった
            return std::nullopt;
        }
        if (!git(dep, {"-C", dir.string(), "checkout", "--quiet", "--force", "--detach", commit},
                 i18n::format("コミット {} の取り出し", commit))) {
            return std::nullopt;
        }
        if (!write_file(stamp, commit)) {
            std::filesystem::remove(stamp, ec);
        }
        lock(dep, commit);
        return dir;
    }

    // git を実行して、成功したかだけを返す（エラーは報告しない）。
    static bool run_quiet(std::vector<std::string> args) {
        const std::optional<std::filesystem::path> program = find_in_path("git");
        if (!program) {
            return false;
        }
        args.insert(args.begin(), program->string());
        const auto result = run_command(args, git_environment());
        return result && result->status == 0;
    }

    void lock(const Dependency& dep, std::string commit) {
        new_lock_.packages.push_back({
            .name = dep.name,
            .git = dep.git,
            .rev = dep.rev,
            .tag = dep.tag,
            .branch = dep.branch,
            .commit = std::move(commit),
        });
    }
};

} // namespace

std::optional<Lockfile> parse_lockfile(const source::SourceFile& file,
                                       diag::DiagnosticEngine& diagnostics) {
    const source::Span whole{.file = file.id(), .begin = 0, .end = 0};
    const auto invalid = [&](std::string message) -> std::optional<Lockfile> {
        diagnostics.report(Diagnostic::error(Code::DependencyFailed, std::move(message))
                               .primary(whole)
                               .help(i18n::tr("kirsch.lock を消すと、次のビルドで作り直す")));
        return std::nullopt;
    };
    toml::table root;
    // toml++ は構文の誤りを例外で知らせる。kirsch のコードは例外を使わない方針
    // (docs/tech-stack.md §2.1) なので、toml++ との境界であるここでだけ受け止める
    try {
        root = toml::parse(file.text(), std::string_view{file.path()});
    } catch (const toml::parse_error& e) {
        return invalid(i18n::format("kirsch.lock の構文が正しくない: {}", e.description()));
    }
    const toml::node* version = root.get("version");
    if (version == nullptr || version->value<std::int64_t>() != kLockfileVersion) {
        return invalid(i18n::format("kirsch.lock の version が {} でない", kLockfileVersion));
    }
    Lockfile lock;
    if (const toml::node* cpp = root.get("cpp")) {
        const toml::table* table = cpp->as_table();
        const toml::node* baseline = table != nullptr ? table->get("vcpkg-baseline") : nullptr;
        if (table == nullptr || (baseline != nullptr && !baseline->is_string())) {
            return invalid(i18n::tr("kirsch.lock の [cpp] vcpkg-baseline は文字列で書く"));
        }
        if (baseline != nullptr) {
            lock.vcpkg_baseline = baseline->value<std::string>().value_or("");
            if (!lock.vcpkg_baseline.empty() && !is_git_commit(lock.vcpkg_baseline)) {
                return invalid(
                    i18n::tr("kirsch.lock の [cpp] vcpkg-baseline がコミットの名前（16 進数の "
                             "40 文字）ではない"));
            }
        }
    }
    const toml::node* packages = root.get("package");
    if (packages == nullptr) {
        return lock;
    }
    const toml::array* array = packages->as_array();
    if (array == nullptr) {
        return invalid(i18n::tr("kirsch.lock の package は [[package]] の並びで書く"));
    }
    for (const toml::node& node : *array) {
        const toml::table* table = node.as_table();
        if (table == nullptr) {
            return invalid(i18n::tr("kirsch.lock の package は [[package]] の並びで書く"));
        }
        const auto get = [&](std::string_view key) -> std::string {
            const toml::node* value = table->get(key);
            return value == nullptr ? std::string{} : value->value<std::string>().value_or("");
        };
        LockedPackage locked{
            .name = get("name"),
            .git = get("git"),
            .rev = get("rev"),
            .tag = get("tag"),
            .branch = get("branch"),
            .commit = get("commit"),
        };
        if (locked.name.empty() || locked.git.empty() || locked.commit.empty()) {
            return invalid(i18n::tr("kirsch.lock の [[package]] に name・git・commit がない"));
        }
        // kirsch.lock も他人が書いたものかもしれない。git に渡す値を確かめる
        if (!is_git_commit(locked.commit)) {
            return invalid(i18n::format("kirsch.lock の [[package]] {} の commit `{}` がコミットの"
                                        "名前（16 進数の 40 文字）ではない",
                                        locked.name, locked.commit));
        }
        lock.packages.push_back(std::move(locked));
    }
    return lock;
}

std::string format_lockfile(const Lockfile& lock) {
    std::string text = std::format("# Generated by kirsch. Do not edit by hand.\n"
                                   "version = {}\n",
                                   kLockfileVersion);
    if (!lock.vcpkg_baseline.empty()) {
        text += std::format("\n[cpp]\nvcpkg-baseline = {}\n", toml_string(lock.vcpkg_baseline));
    }
    for (const LockedPackage& p : lock.packages) {
        text += std::format("\n[[package]]\nname = {}\ngit = {}\n", toml_string(p.name),
                            toml_string(p.git));
        if (!p.rev.empty()) {
            text += std::format("rev = {}\n", toml_string(p.rev));
        }
        if (!p.tag.empty()) {
            text += std::format("tag = {}\n", toml_string(p.tag));
        }
        if (!p.branch.empty()) {
            text += std::format("branch = {}\n", toml_string(p.branch));
        }
        text += std::format("commit = {}\n", toml_string(p.commit));
    }
    return text;
}

namespace {

// root の kirsch.lock を読む。なければ空の Lockfile。
std::expected<Lockfile, diag::Diagnostic> read_lockfile(const std::filesystem::path& root) {
    const std::filesystem::path path = root / "kirsch.lock";
    const std::optional<std::string> text = read_file(path);
    if (!text) {
        return Lockfile{};
    }
    source::SourceManager sources;
    diag::DiagnosticEngine diagnostics;
    const auto id = sources.add_file(path.string(), *text);
    if (!id) {
        return std::unexpected{diag::load_error_diagnostic(id.error())};
    }
    std::optional<Lockfile> lock = parse_lockfile(sources.file(*id), diagnostics);
    if (!lock) {
        // 位置は表示できない（sources がここで消える）ので、メッセージだけを返す
        Diagnostic d = diagnostics.diagnostics().front();
        d.labels.clear();
        return std::unexpected{std::move(d).note(i18n::format("ファイル: {}", path.string()))};
    }
    return std::move(*lock);
}

} // namespace

std::expected<std::string, diag::Diagnostic>
locked_vcpkg_baseline(const std::filesystem::path& root) {
    auto lock = read_lockfile(root);
    if (!lock) {
        return std::unexpected{std::move(lock.error())};
    }
    return std::move(lock->vcpkg_baseline);
}

std::expected<void, diag::Diagnostic> lock_vcpkg_baseline(const std::filesystem::path& root,
                                                          const std::string& baseline) {
    auto lock = read_lockfile(root);
    if (!lock) {
        return std::unexpected{std::move(lock.error())};
    }
    lock->vcpkg_baseline = baseline;
    const std::filesystem::path path = root / "kirsch.lock";
    if (!write_file(path, format_lockfile(*lock))) {
        return std::unexpected{Diagnostic::error(Code::CannotWriteFile,
                                                 i18n::format("{} を書き込めない", path.string()))};
    }
    return {};
}

std::optional<std::vector<Package>> resolve_packages(const std::filesystem::path& root,
                                                     const Manifest& manifest,
                                                     source::SourceManager& sources,
                                                     diag::DiagnosticEngine& diagnostics) {
    return Resolver{root, sources, diagnostics}.run(manifest);
}

} // namespace kirsch::driver
