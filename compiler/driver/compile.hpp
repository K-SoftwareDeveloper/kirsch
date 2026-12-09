#pragma once

// .ks ファイルを C++ のソースにするまで（docs/spec.md §2 の前半）。
//
//   読み込み → 字句解析・構文解析 → 意味解析 → 入口の検査 → KIR への変換 → C++ 生成
//
// 型エラーなどはすべてここで見つけて報告する。ここを通った C++ がコンパイルできなければ
// kirsch のバグ（docs/spec.md §2）。

#include "codegen/cpp.hpp"
#include "diag/diagnostic.hpp"
#include "sema/sema.hpp"
#include "source/source_manager.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace kirsch::driver {

// path の .ks ファイルを入口のモジュールとするプログラムを C++ のソースにする。import した
// モジュールは、path のあるディレクトリから探す（compile_program）。
[[nodiscard]] std::optional<std::string> compile_to_cpp(const std::string& path,
                                                        source::SourceManager& sources,
                                                        diag::DiagnosticEngine& diagnostics);

// root_file を入口のモジュールとするプログラムを C++ のソースにする。エラーがあれば
// diagnostics に報告して nullopt を返す（警告だけなら C++ を返す）。ファイルは sources に
// 登録する（診断の表示に使う）。
//
// `import a.b;` のモジュールは src_dir/a/b.ks から読む。入口のモジュールから import を
// たどって届くモジュールだけを読む（ファイルがなければ意味解析が E0013 を報告する）。
[[nodiscard]] std::optional<std::string> compile_program(const std::filesystem::path& root_file,
                                                         const std::filesystem::path& src_dir,
                                                         source::SourceManager& sources,
                                                         diag::DiagnosticEngine& diagnostics);

// compile_program と同じだが、モジュールごとの .hpp / .cpp にする（codegen::generate_cpp_files）。
// プロジェクトのビルドで使う。
[[nodiscard]] std::optional<std::vector<codegen::CppFile>>
compile_program_files(const std::filesystem::path& root_file, const std::filesystem::path& src_dir,
                      source::SourceManager& sources, diag::DiagnosticEngine& diagnostics);

// 実行ファイルの入口になる main 関数があり、形が正しいか検査する（E0003 / E0004）。
// 入口になれるのは `void main()` と `int main()`（i32。戻り値が終了コードになる）だけ。
// analysis はエラーなく終わった意味解析の結果、file は解析したファイル。
void check_entry_point(const sema::Analysis& analysis, const source::SourceFile& file,
                       diag::DiagnosticEngine& diagnostics);

} // namespace kirsch::driver
