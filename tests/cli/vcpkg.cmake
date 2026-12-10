# vcpkg から取得した C/C++ ライブラリを使う（docs/spec.md §11.2、compiler/driver/vcpkg.hpp）。
#
#   cmake -DKIRSCH=<kirsch の実行ファイル> -DWORK=<作業ディレクトリ> -P vcpkg.cmake
#
# 環境変数 KIRSCH_VCPKG_ROOT の vcpkg を使う（tests/cli/CMakeLists.txt が、kirsch のビルドに
# 使った vcpkg を設定する）。ライブラリ（fmt）のソースを取得するので、ネットワークが要る
# （vcpkg のバイナリキャッシュにあれば要らない）。
#
# kirsch add --cpp → kirsch.toml・kirsch.lock・target/vcpkg.json → fmt を使うプログラムの実行
# （プロジェクトの C++ のソースからも fmt を使う）を確かめる。

cmake_minimum_required(VERSION 3.25)

if(NOT KIRSCH OR NOT WORK)
    message(FATAL_ERROR "KIRSCH と WORK を指定する")
endif()
if("$ENV{KIRSCH_VCPKG_ROOT}" STREQUAL "")
    message(FATAL_ERROR "環境変数 KIRSCH_VCPKG_ROOT を設定する")
endif()

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
set(app "${WORK}/app")

function(kirsch_run out_code out_stdout out_stderr dir)
    execute_process(
        COMMAND "${KIRSCH}" ${ARGN}
        WORKING_DIRECTORY "${dir}"
        RESULT_VARIABLE code
        OUTPUT_VARIABLE stdout
        ERROR_VARIABLE stderr
    )
    set(${out_code} "${code}" PARENT_SCOPE)
    set(${out_stdout} "${stdout}" PARENT_SCOPE)
    set(${out_stderr} "${stderr}" PARENT_SCOPE)
endfunction()

function(expect_eq what actual expected)
    if(NOT "${actual}" STREQUAL "${expected}")
        message(FATAL_ERROR "${what}: `${expected}` のはずが `${actual}`")
    endif()
endfunction()

kirsch_run(code out err "${WORK}" new app)
expect_eq("kirsch new の終了コード" "${code}" "0")

# --- kirsch add --cpp ------------------------------------------------------------
kirsch_run(code out err "${app}" add --cpp fmt)
expect_eq("kirsch add --cpp fmt の終了コード（${err}）" "${code}" "0")
file(READ "${app}/kirsch.toml" manifest)
if(NOT manifest MATCHES "\n\\[cpp\\.dependencies\\]\nfmt = \"[0-9.]+\"\n")
    message(FATAL_ERROR "kirsch.toml に fmt の版を書いていない:\n${manifest}")
endif()
kirsch_run(code out err "${app}" add --cpp fmt)
expect_eq("同じライブラリをもう一度 add したときの終了コード" "${code}" "1")
kirsch_run(code out err "${app}" add --cpp no-such-library-xyz)
expect_eq("vcpkg にないライブラリを add したときの終了コード" "${code}" "1")

# --- fmt を使うプログラム --------------------------------------------------------
file(WRITE "${app}/src/report.hpp" [=[
#pragma once
#include <string>
std::string row(const std::string& name, double amount);
std::string format_with(const std::string& pattern, int value);
]=])
file(WRITE "${app}/src/report.cpp" [=[
#include "report.hpp"
#include <fmt/format.h>
std::string row(const std::string& name, double amount) {
    return fmt::format("{:<6}|{:>7.2f}", name, amount);
}
std::string format_with(const std::string& pattern, int value) {
    return fmt::format(fmt::runtime(pattern), value);
}
]=])
file(WRITE "${app}/src/main.ks" [=[
import cpp "<fmt/format.h>";
import cpp "report.hpp";

// fmt の型を直接使う
extern cpp "fmt" {
    struct format_int {
        format_int(i64 value);
        usize size() const;
        string str() const;
    }
}

// fmt を使うプロジェクトの C++ の関数
extern cpp {
    string row(string name, f64 amount);
    string format_with(string pattern, i32 value);
}

void main() {
    format_int n = format_int(9876543210);
    println(n.str());
    println(n.size());
    println(row("tea", 3.5));
    println(format_with("<\{:^5\}>", 7));
    println(format_with("\{:x", 7));
}
]=])
kirsch_run(code out err "${app}" run)
expect_eq("fmt を使うプログラムの終了コード（C++ の例外で panic する。${err}）" "${code}" "101")
expect_eq("fmt を使うプログラムの出力" "${out}"
          "9876543210\n10\ntea   |   3.50\n<  7  >\n")
string(FIND "${err}" "C++ の関数 `format_with` が例外を投げた" at)
if(at EQUAL -1)
    message(FATAL_ERROR "fmt の例外が panic になっていない:\n${err}")
endif()

# ベースラインを kirsch.lock に書き、vcpkg の manifest を生成する
file(READ "${app}/kirsch.lock" lock)
if(NOT lock MATCHES "\\[cpp\\]\nvcpkg-baseline = \"[0-9a-f]+\"")
    message(FATAL_ERROR "kirsch.lock に vcpkg のベースラインがない:\n${lock}")
endif()
file(READ "${app}/target/vcpkg.json" vcpkg_json)
if(NOT vcpkg_json MATCHES "\"name\": \"fmt\"" OR NOT vcpkg_json MATCHES "\"builtin-baseline\"")
    message(FATAL_ERROR "target/vcpkg.json が正しくない:\n${vcpkg_json}")
endif()

# --release でもビルドできる（ライブラリは debug と共有する）
kirsch_run(code out err "${app}" build --release)
expect_eq("kirsch build --release の終了コード（${err}）" "${code}" "0")
