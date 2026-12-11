# 同梱のライブラリ（docs/spec.md §11.4）と、システムのライブラリ（[system.dependencies]。§11.2）。
#
#   cmake -DKIRSCH=<kirsch の実行ファイル> -DWORK=<作業ディレクトリ> -P bundled.cmake
#
# 環境変数 KIRSCH_LIB_DIR で、作業ディレクトリに作った同梱のライブラリの置き場所を使う。その
# ライブラリは、pkg-config で探す「システムのライブラリ」（作業ディレクトリに置いた .pc。
# PKG_CONFIG_PATH で見せる）を使う。pkg-config がないときは、システムのライブラリなしで確かめる。

cmake_minimum_required(VERSION 3.25)

if(NOT KIRSCH OR NOT WORK)
    message(FATAL_ERROR "KIRSCH と WORK を指定する")
endif()

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
set(app "${WORK}/app")
set(libs "${WORK}/libs")
set(ENV{KIRSCH_LIB_DIR} "${libs}")
find_program(PKG_CONFIG pkg-config)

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

function(expect_contains what text part)
    string(FIND "${text}" "${part}" at)
    if(NOT at GREATER_EQUAL 0)
        message(FATAL_ERROR "${what}: `${part}` が含まれていない:\n${text}")
    endif()
endfunction()

# --- 同梱のライブラリ（greet） ----------------------------------------------------
# モジュールが 2 つ（greet.words が greet.extra を使う）と、C++ のソース（src/ の .cpp）
file(WRITE "${libs}/greet/kirsch.toml" [=[
[package]
name = "greet"
version = "0.1.0"
]=])
file(WRITE "${libs}/greet/src/extra.kirsch" [=[
public string mark() => "!";
]=])
file(WRITE "${libs}/greet/src/words.kirsch" [=[
import cpp "greet_native.hpp";
import greet.extra;

extern cpp {
    i32 greet_native_count();
}

public string hello(string name) => "こんにちは、{name}{extra.mark()}";

public int count() => int(greet_native_count());
]=])
file(WRITE "${libs}/greet/src/greet_native.hpp" [=[
#pragma once
int greet_native_count();
]=])
file(WRITE "${libs}/greet/src/greet_native.cpp" [=[
#include "greet_native.hpp"
int greet_native_count() { return 3; }
]=])

kirsch_run(code out err "${WORK}" new app)
expect_eq("kirsch new の終了コード" "${code}" "0")
file(WRITE "${app}/src/main.kirsch" [=[
import greet.words;

void main() {
    println(words.hello("kirsch"));
    println(words.count());
}
]=])
kirsch_run(code out err "${app}" run)
expect_eq("同梱のライブラリを使うプログラムの終了コード（${err}）" "${code}" "0")
expect_eq("同梱のライブラリを使うプログラムの出力" "${out}" "こんにちは、kirsch!\n3\n")
# kirsch.toml には書き足さない
file(READ "${app}/kirsch.toml" manifest)
string(FIND "${manifest}" "greet" at)
expect_eq("kirsch.toml に同梱のライブラリを書き足していない" "${at}" "-1")

# 同梱のライブラリにないモジュール
file(WRITE "${app}/src/main.kirsch" [=[
import greet.nothing;

void main() {}
]=])
kirsch_run(code out err "${app}" build)
expect_eq("同梱のライブラリにないモジュールの終了コード" "${code}" "1")

# --- システムのライブラリ（pkg-config） ------------------------------------------
if(NOT PKG_CONFIG)
    message(STATUS "pkg-config がないので、システムのライブラリは確かめない")
    return()
endif()

file(WRITE "${WORK}/system/include/fakesys.h" [=[
#pragma once
#ifndef FAKESYS_ENABLED
#error "pkg-config の Cflags が渡されていない"
#endif
static inline int fakesys_answer(void) { return 42; }
]=])
# .pc は <prefix>/lib/pkgconfig に置く（Windows の pkgconf は .pc の場所から prefix を決め直す）
file(WRITE "${WORK}/system/lib/pkgconfig/fakesys.pc" "\
prefix=${WORK}/system
Name: fakesys
Description: kirsch のテスト用
Version: 1.2.0
Cflags: -I\${prefix}/include -DFAKESYS_ENABLED=1
")
set(ENV{PKG_CONFIG_PATH} "${WORK}/system/lib/pkgconfig")

file(WRITE "${libs}/sys/kirsch.toml" [=[
[package]
name = "sys"
version = "0.1.0"

[system.dependencies]
fakesys = "1.0"
]=])
file(WRITE "${libs}/sys/src/answer.kirsch" [=[
import cpp "<fakesys.h>";

extern cpp {
    i32 fakesys_answer();
}

public int get() => int(fakesys_answer());
]=])
file(WRITE "${app}/src/main.kirsch" [=[
import sys.answer;

void main() {
    println(answer.get());
}
]=])
kirsch_run(code out err "${app}" run)
expect_eq("システムのライブラリを使うプログラムの終了コード（${err}）" "${code}" "0")
expect_eq("システムのライブラリを使うプログラムの出力" "${out}" "42\n")

# 版が足りない
file(WRITE "${libs}/sys/kirsch.toml" [=[
[package]
name = "sys"
version = "0.1.0"

[system.dependencies]
fakesys = "2.0"
]=])
kirsch_run(code out err "${app}" build)
expect_eq("システムのライブラリの版が足りないときの終了コード" "${code}" "1")
expect_contains("システムのライブラリの版が足りないときのエラー" "${err}" "fakesys>=2.0")

# プロジェクトの kirsch.toml にも書ける
file(WRITE "${app}/kirsch.toml" [=[
[package]
name = "app"
version = "0.1.0"

[system.dependencies]
fakesys = "1.2"
]=])
file(WRITE "${app}/src/main.kirsch" [=[
import cpp "<fakesys.h>";

extern cpp {
    i32 fakesys_answer();
}

void main() {
    println(fakesys_answer());
}
]=])
kirsch_run(code out err "${app}" run)
expect_eq("プロジェクトの [system.dependencies] の終了コード（${err}）" "${code}" "0")
expect_eq("プロジェクトの [system.dependencies] の出力" "${out}" "42\n")
