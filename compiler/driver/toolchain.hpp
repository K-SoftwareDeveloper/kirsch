#pragma once

// 生成した C++ をコンパイルするための道具立て（docs/tech-stack.md §4）。
//
// .kirsch ファイルを直接ビルドするときは、C++ コンパイラを直接呼ぶ（compile_cpp）。プロジェクトの
// ビルドは CMake + Ninja を使う（cmake_build.hpp）。どちらも同じコンパイラとオプションを使う。
//
// ## C++ コンパイラの探し方
//
//   1. 環境変数 CXX（`ccache clang++` のように前に別のコマンドを付けてもよい）
//   2. PATH にある clang++ → g++ → c++ の順（Windows では clang++.exe なども探す）
//
// ## ランタイムのヘッダの探し方
//
//   1. 環境変数 KIRSCH_RUNTIME_INCLUDE
//   2. kirsch の実行ファイルから見た ../share/kirsch/runtime/include（インストールした場合）
//   3. kirsch をビルドしたソースツリーの runtime/include（開発中）
//
// どれも kirsch/runtime.hpp があるディレクトリだけを採用する。
//
// ## コンパイルのオプション
//
//   共通       -std=c++23 -fno-exceptions -I<ランタイム>
//   デバッグ   -g -O0（オーバーフローを検出する）
//   リリース   -O2 -DNDEBUG（オーバーフローはラップアラウンド）
//   Windows    -static（MinGW の DLL がなくても動くように）。実行ファイルには .exe を付ける
//
// 環境変数 KIRSCH_CXXFLAGS に書いたオプション（空白区切り）を最後に足す。テストで生成コードを
// `-Wall -Werror` でコンパイルするのに使う（docs/tech-stack.md §2.5）。

#include "diag/diagnostic.hpp"

#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kirsch::driver {

struct Toolchain {
    // C++ コンパイラを起動するコマンド（先頭がプログラム、残りはその引数）。
    std::vector<std::string> cxx;
    // kirsch/runtime.hpp のあるディレクトリ。
    std::filesystem::path runtime_include;
};

struct CompileOptions {
    bool release = false;
    // 足すインクルードパス（`import cpp "mylib.hpp"` のヘッダを探す所）。
    std::vector<std::filesystem::path> include_dirs;
    // C++ の関数を呼ぶラッパーのソース（codegen::generate_cpp_bridge）。空でなければ、例外を
    // 有効にして別にコンパイルし、一緒にリンクする。
    std::filesystem::path bridge;
    // source も例外を有効にしてコンパイルするなら true（C++ のヘッダをインクルードするとき）。
    bool exceptions = false;
};

// name のプログラムを PATH から探す（name に / が含まれていれば、そのパスを調べる）。
[[nodiscard]] std::optional<std::filesystem::path> find_in_path(const std::string& name);

// 環境変数の値。設定されていないか空なら nullopt。
[[nodiscard]] std::optional<std::string> env_value(const char* name);

struct CommandResult {
    int status = -1;
    // 標準出力と標準エラー出力を合わせたもの。
    std::string output;
};

// コマンドを実行して、終了コードと出力を返す。extra_env は足す環境変数。起動できなければ
// その理由を返す。
[[nodiscard]] std::expected<CommandResult, std::string>
run_command(const std::vector<std::string>& args,
            const std::vector<std::pair<std::string, std::string>>& extra_env = {});

// コンパイラ・CMake を起動するときに足す環境変数。Windows で一時ディレクトリのパスに ASCII で
// ない文字があれば、TMPDIR・TMP・TEMP をその 8.3 形式の短いパス（ASCII なら）にする。MinGW の
// GCC のドライバ・collect2・binutils はファイル名と一時ディレクトリを ANSI のコードページで扱う
// ため（docs/tech-stack.md §6.1）。ほかは空。
[[nodiscard]] std::vector<std::pair<std::string, std::string>> compiler_env();

// text を空白で区切る（引用符やエスケープは扱わない）。
[[nodiscard]] std::vector<std::string> split_words(std::string_view text);

// C++ コンパイラとランタイムを探す。見つからなければ E0005 / E0007 の診断を返す。
[[nodiscard]] std::expected<Toolchain, diag::Diagnostic> find_toolchain();

// C++ のソース source をコンパイルして、実行ファイル output を作る。失敗したら E0006 の診断を
// 返す（コンパイラの出力を note に入れる）。options.bridge があれば、それだけは例外を有効にして
// （-fexceptions）コンパイルする（docs/spec.md §9.2）。
[[nodiscard]] std::expected<void, diag::Diagnostic> compile_cpp(const Toolchain& toolchain,
                                                                const std::filesystem::path& source,
                                                                const std::filesystem::path& output,
                                                                const CompileOptions& options);

} // namespace kirsch::driver
