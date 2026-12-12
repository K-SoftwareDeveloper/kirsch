# ASCII でない文字を含むパス（docs/tech-stack.md §6.1）。Windows では、kirx の内部の UTF-8 の
# パスが ANSI のコードページに変換されて壊れないことを確かめる（ほかの OS でも同じことを確かめる）。
#
#   cmake -DKIRX=<kirx の実行ファイル> -DWORK=<作業ディレクトリ> -P unicode_path.cmake
#
# 日本語のディレクトリで: 1 つのファイルの kirx run（ファイル名も日本語。std.io で日本語の名前の
# ファイルを読み書きする）→ kirx build → コンパイルエラーの表示 → プロジェクトの kirx run →
# （VCPKG_ROOT があれば）vcpkg のライブラリ（fmt）を使うプロジェクト。一時ディレクトリ（TMPDIR・
# TMP・TEMP）も日本語のディレクトリにする（kirx の作業ディレクトリ・コンパイラの一時ファイル）。

cmake_minimum_required(VERSION 3.25)

if(NOT KIRX OR NOT WORK)
    message(FATAL_ERROR "KIRX と WORK を指定する")
endif()

file(REMOVE_RECURSE "${WORK}")
set(dir "${WORK}/日本語のディレクトリ")
file(MAKE_DIRECTORY "${dir}")
# Windows で kirx が GCC を使うとき（CXX が clang でない）は、ANSI のコードページで表せない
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

function(kirx_run out_code out_stdout out_stderr dir)
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E env ${temp_env} "${KIRX}" ${ARGN}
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
file(WRITE "${dir}/こんにちは.kirx" [=[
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
kirx_run(code out err "${dir}" run こんにちは.kirx)
expect_eq("kirx run こんにちは.kirx の終了コード（${err}）" "${code}" "0")
expect_eq("kirx run こんにちは.kirx の出力" "${out}" "読んだ: こんにちは\ntrue\n24\n")
file(READ "${dir}/出力.txt" written)
expect_eq("出力.txt の中身" "${written}" "こんにちは、世界")

# 絶対パスで渡しても、ほかのディレクトリからでも動く
file(REMOVE "${dir}/出力.txt")
kirx_run(code out err "${dir}" run "${dir}/こんにちは.kirx")
expect_eq("絶対パスでの kirx run の終了コード（${err}）" "${code}" "0")

kirx_run(code out err "${dir}" build こんにちは.kirx)
expect_eq("kirx build こんにちは.kirx の終了コード（${err}）" "${code}" "0")
if(NOT EXISTS "${dir}/こんにちは${exe}")
    message(FATAL_ERROR "こんにちは${exe} がない")
endif()
execute_process(COMMAND "${dir}/こんにちは${exe}" WORKING_DIRECTORY "${dir}"
    RESULT_VARIABLE code OUTPUT_VARIABLE out ERROR_VARIABLE err)
expect_eq("こんにちは${exe} の終了コード（${err}）" "${code}" "0")
expect_eq("こんにちは${exe} の出力" "${out}" "読んだ: こんにちは\ntrue\n24\n")

# 開けないファイルのエラーに、日本語のパスがそのまま出る
file(WRITE "${dir}/ない.kirx" [=[
import std.io;

void main() {
    println(io.read_file("存在しない.txt").unwrap_err().contains("存在しない.txt"));
    println(io.file_exists("存在しない.txt"));
}
]=])
kirx_run(code out err "${dir}" run ない.kirx)
expect_eq("ない.kirx の終了コード（${err}）" "${code}" "0")
expect_eq("ない.kirx の出力" "${out}" "true\nfalse\n")

# コンパイルエラーの表示に、日本語のファイル名がそのまま出る
file(WRITE "${dir}/エラー.kirx" "void main() {\n    int x = \"文字列\";\n}\n")
kirx_run(code out err "${dir}" build エラー.kirx)
expect_eq("エラー.kirx の終了コード" "${code}" "1")
if(NOT err MATCHES "エラー\\.kirx:2")
    message(FATAL_ERROR "エラーの位置に エラー.kirx:2 が出ていない: ${err}")
endif()

# --- プロジェクト ------------------------------------------------------------
kirx_run(code out err "${dir}" new app)
expect_eq("kirx new の終了コード（${err}）" "${code}" "0")
kirx_run(code out err "${dir}/app" run)
expect_eq("プロジェクトの kirx run の終了コード（${err}）" "${code}" "0")
expect_eq("プロジェクトの kirx run の出力" "${out}" "Hello, world!\n")
if(NOT EXISTS "${dir}/app/target/debug/app${exe}")
    message(FATAL_ERROR "target/debug/app${exe} がない")
endif()

# --- vcpkg のライブラリ（リンクするライブラリも ASCII でない文字を含むパスにある）-----------
if(full AND DEFINED ENV{VCPKG_ROOT})
    kirx_run(code out err "${dir}" new 書式)
    if(NOT code EQUAL 0)
        # パッケージの名前に使えない（ASCII でない）なら、ディレクトリだけ日本語にする
        file(MAKE_DIRECTORY "${dir}/書式")
        kirx_run(code out err "${dir}/書式" new fmtapp)
        expect_eq("kirx new fmtapp の終了コード（${err}）" "${code}" "0")
        set(fmt_app "${dir}/書式/fmtapp")
    else()
        set(fmt_app "${dir}/書式")
    endif()
    kirx_run(code out err "${fmt_app}" add --cpp fmt)
    expect_eq("kirx add --cpp fmt の終了コード（${err}）" "${code}" "0")
    file(WRITE "${fmt_app}/src/main.kirx" [=[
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
    kirx_run(code out err "${fmt_app}" run)
    expect_eq("fmt を使うプロジェクトの終了コード（${err}）" "${code}" "0")
    expect_eq("fmt を使うプロジェクトの出力" "${out}" "1234567\n")
endif()
