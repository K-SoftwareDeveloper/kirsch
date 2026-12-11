# ASCII でない文字を含むパス（docs/tech-stack.md §6.1）。Windows では、kirsch の内部の UTF-8 の
# パスが ANSI のコードページに変換されて壊れないことを確かめる（ほかの OS でも同じことを確かめる）。
#
#   cmake -DKIRSCH=<kirsch の実行ファイル> -DWORK=<作業ディレクトリ> -P unicode_path.cmake
#
# 日本語のディレクトリで: 1 つのファイルの kirsch run（ファイル名も日本語。std.io で日本語の名前の
# ファイルを読み書きする）→ kirsch build → コンパイルエラーの表示 → プロジェクトの kirsch run →
# （VCPKG_ROOT があれば）vcpkg のライブラリ（fmt）を使うプロジェクト。一時ディレクトリ（TMPDIR・
# TMP・TEMP）も日本語のディレクトリにする（kirsch の作業ディレクトリ・コンパイラの一時ファイル）。

cmake_minimum_required(VERSION 3.25)

if(NOT KIRSCH OR NOT WORK)
    message(FATAL_ERROR "KIRSCH と WORK を指定する")
endif()

file(REMOVE_RECURSE "${WORK}")
set(dir "${WORK}/日本語のディレクトリ")
file(MAKE_DIRECTORY "${dir}")
# Windows で kirsch が GCC を使うとき（CXX が clang でない）は、ANSI のコードページで表せない
# 文字の一時ディレクトリ・リンクするライブラリは扱えない（docs/tech-stack.md §6.1）。そのときは
# 一時ディレクトリを変えず、vcpkg のライブラリは確かめない
set(full ON)
if(CMAKE_HOST_WIN32 AND NOT "$ENV{CXX}" MATCHES "clang")
    set(full OFF)
endif()
set(temp "${WORK}/一時ファイル")
file(MAKE_DIRECTORY "${temp}")
if(CMAKE_HOST_WIN32)
    # Windows のプログラムには \ 区切りのパスを渡す
    file(TO_NATIVE_PATH "${temp}" temp)
endif()
set(temp_env "")
if(full)
    set(temp_env "TMPDIR=${temp}" "TMP=${temp}" "TEMP=${temp}")
endif()

function(kirsch_run out_code out_stdout out_stderr dir)
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E env ${temp_env} "${KIRSCH}" ${ARGN}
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

set(exe "")
if(CMAKE_HOST_WIN32)
    set(exe ".exe")
endif()

# --- 1 つのファイル ----------------------------------------------------------
file(WRITE "${dir}/データ.txt" "こんにちは")
file(WRITE "${dir}/こんにちは.kirsch" [=[
import std.io;

void main() {
    string text = io.read_file("データ.txt").unwrap();
    println("読んだ: {text}");
    io.write_file("出力.txt", text + "、世界").unwrap();
    println(io.file_exists("出力.txt"));
    List<u8> bytes = io.read_bytes("出力.txt").unwrap();
    println(bytes.len);
}
]=])
kirsch_run(code out err "${dir}" run こんにちは.kirsch)
expect_eq("kirsch run こんにちは.kirsch の終了コード（${err}）" "${code}" "0")
expect_eq("kirsch run こんにちは.kirsch の出力" "${out}" "読んだ: こんにちは\ntrue\n24\n")
file(READ "${dir}/出力.txt" written)
expect_eq("出力.txt の中身" "${written}" "こんにちは、世界")

# 絶対パスで渡しても、ほかのディレクトリからでも動く
file(REMOVE "${dir}/出力.txt")
kirsch_run(code out err "${dir}" run "${dir}/こんにちは.kirsch")
expect_eq("絶対パスでの kirsch run の終了コード（${err}）" "${code}" "0")

kirsch_run(code out err "${dir}" build こんにちは.kirsch)
expect_eq("kirsch build こんにちは.kirsch の終了コード（${err}）" "${code}" "0")
if(NOT EXISTS "${dir}/こんにちは${exe}")
    message(FATAL_ERROR "こんにちは${exe} がない")
endif()
execute_process(COMMAND "${dir}/こんにちは${exe}" WORKING_DIRECTORY "${dir}"
    RESULT_VARIABLE code OUTPUT_VARIABLE out ERROR_VARIABLE err)
expect_eq("こんにちは${exe} の終了コード（${err}）" "${code}" "0")
expect_eq("こんにちは${exe} の出力" "${out}" "読んだ: こんにちは\ntrue\n24\n")

# 開けないファイルのエラーに、日本語のパスがそのまま出る
file(WRITE "${dir}/ない.kirsch" [=[
import std.io;

void main() {
    println(io.read_file("存在しない.txt").unwrap_err().contains("存在しない.txt"));
    println(io.file_exists("存在しない.txt"));
}
]=])
kirsch_run(code out err "${dir}" run ない.kirsch)
expect_eq("ない.kirsch の終了コード（${err}）" "${code}" "0")
expect_eq("ない.kirsch の出力" "${out}" "true\nfalse\n")

# コンパイルエラーの表示に、日本語のファイル名がそのまま出る
file(WRITE "${dir}/エラー.kirsch" "void main() {\n    int x = \"文字列\";\n}\n")
kirsch_run(code out err "${dir}" build エラー.kirsch)
expect_eq("エラー.kirsch の終了コード" "${code}" "1")
if(NOT err MATCHES "エラー\\.kirsch:2")
    message(FATAL_ERROR "エラーの位置に エラー.kirsch:2 が出ていない: ${err}")
endif()

# --- プロジェクト ------------------------------------------------------------
kirsch_run(code out err "${dir}" new app)
expect_eq("kirsch new の終了コード（${err}）" "${code}" "0")
kirsch_run(code out err "${dir}/app" run)
expect_eq("プロジェクトの kirsch run の終了コード（${err}）" "${code}" "0")
expect_eq("プロジェクトの kirsch run の出力" "${out}" "Hello, world!\n")
if(NOT EXISTS "${dir}/app/target/debug/app${exe}")
    message(FATAL_ERROR "target/debug/app${exe} がない")
endif()

# --- vcpkg のライブラリ（リンクするライブラリも ASCII でない文字を含むパスにある）-----------
if(full AND DEFINED ENV{VCPKG_ROOT})
    kirsch_run(code out err "${dir}" new 書式)
    if(NOT code EQUAL 0)
        # パッケージの名前に使えない（ASCII でない）なら、ディレクトリだけ日本語にする
        file(MAKE_DIRECTORY "${dir}/書式")
        kirsch_run(code out err "${dir}/書式" new fmtapp)
        expect_eq("kirsch new fmtapp の終了コード（${err}）" "${code}" "0")
        set(fmt_app "${dir}/書式/fmtapp")
    else()
        set(fmt_app "${dir}/書式")
    endif()
    kirsch_run(code out err "${fmt_app}" add --cpp fmt)
    expect_eq("kirsch add --cpp fmt の終了コード（${err}）" "${code}" "0")
    file(WRITE "${fmt_app}/src/main.kirsch" [=[
import cpp "<fmt/format.h>";

extern cpp "fmt" {
    struct format_int {
        format_int(i64 value);
        string str() const;
    }
}

void main() {
    println(format_int(1234567).str());
}
]=])
    kirsch_run(code out err "${fmt_app}" run)
    expect_eq("fmt を使うプロジェクトの終了コード（${err}）" "${code}" "0")
    expect_eq("fmt を使うプロジェクトの出力" "${out}" "1234567\n")
endif()
