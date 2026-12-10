# C++ との連携（docs/spec.md §9、§11.2）。
#
#   cmake -DKIRSCH=<kirsch の実行ファイル> -DWORK=<作業ディレクトリ> -P cpp.cmake
#
# C++ の関数が投げた例外は、境界で捕まえて panic する（呼んだ .kirsch の行を表示する）ことを、
# .kirsch ファイルを直接ビルドするときとプロジェクトのビルドで確かめる。

cmake_minimum_required(VERSION 3.25)

if(NOT KIRSCH OR NOT WORK)
    message(FATAL_ERROR "KIRSCH と WORK を指定する")
endif()

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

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
    if(at EQUAL -1)
        message(FATAL_ERROR "${what}: `${part}` が含まれていない:\n${text}")
    endif()
endfunction()

# --- .kirsch ファイルを直接ビルドする -----------------------------------------------
# C++ の例外は panic になる（終了コード 101）。ヘッダに throw があってもよい
file(WRITE "${WORK}/single/thrower.hpp" [=[
#pragma once
#include <stdexcept>
inline int checked(int n) {
    if (n < 0) {
        throw std::out_of_range("負の数");
    }
    return n;
}
inline int odd() {
    throw 42;
}
]=])
file(WRITE "${WORK}/single/main.kirsch" [=[
import cpp "thrower.hpp";

extern cpp {
    i32 checked(i32 n);
    i32 odd();
}

void main() {
    println(checked(1));
    println(checked(-1));
}
]=])
kirsch_run(code out err "${WORK}/single" run main.kirsch)
expect_eq("C++ の例外の終了コード（${err}）" "${code}" "101")
expect_eq("C++ の例外の前の出力" "${out}" "1\n")
expect_contains("C++ の例外のメッセージ" "${err}"
                "panic: C++ の関数 `checked` が例外を投げた: 負の数")
expect_contains("C++ の例外を投げた関数を呼んだ行" "${err}" "main.kirsch:10")

# std::exception でない例外
file(WRITE "${WORK}/single/odd.kirsch" [=[
import cpp "thrower.hpp";

extern cpp {
    i32 odd();
}

void main() {
    println(odd());
}
]=])
kirsch_run(code out err "${WORK}/single" run odd.kirsch)
expect_eq("std::exception でない例外の終了コード（${err}）" "${code}" "101")
expect_contains("std::exception でない例外のメッセージ" "${err}"
                "C++ の関数 `odd` が例外を投げた（std::exception ではない例外）")

# --emit-cpp はラッパーを隣の .bridge.cpp に書く
kirsch_run(code out err "${WORK}/single" build main.kirsch --emit-cpp "${WORK}/single/out.cpp")
expect_eq("kirsch build --emit-cpp の終了コード（${err}）" "${code}" "0")
if(NOT EXISTS "${WORK}/single/out.bridge.cpp")
    message(FATAL_ERROR "--emit-cpp で out.bridge.cpp を書いていない")
endif()

# --- プロジェクト ---------------------------------------------------------------
kirsch_run(code out err "${WORK}" new app)
expect_eq("kirsch new の終了コード" "${code}" "0")
file(WRITE "${WORK}/app/src/parse.hpp" "#pragma once\n#include <string>\nint parse(const std::string& s);\n")
file(WRITE "${WORK}/app/src/parse.cpp" [=[
#include "parse.hpp"
#include <string>
int parse(const std::string& s) {
    return std::stoi(s);
}
]=])
file(WRITE "${WORK}/app/src/main.kirsch" [=[
import cpp "parse.hpp";

extern cpp {
    i32 parse(string s);
}

void main() {
    println(parse("12") + 1);
    println(parse("abc"));
}
]=])
kirsch_run(code out err "${WORK}/app" run)
expect_eq("プロジェクトの C++ の例外の終了コード（${err}）" "${code}" "101")
expect_eq("プロジェクトの C++ の例外の前の出力" "${out}" "13\n")
expect_contains("プロジェクトの C++ の例外のメッセージ" "${err}" "C++ の関数 `parse` が例外を投げた")
