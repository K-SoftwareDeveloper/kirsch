# git から取得する依存と kirsch.lock（docs/spec.md §11.1、compiler/driver/deps.hpp）。
#
#   cmake -DKIRSCH=<kirsch の実行ファイル> -DGIT=<git> -DWORK=<作業ディレクトリ> -P deps.cmake

cmake_minimum_required(VERSION 3.25)

if(NOT KIRSCH OR NOT GIT OR NOT WORK)
    message(FATAL_ERROR "KIRSCH・GIT・WORK を指定する")
endif()

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
set(lib "${WORK}/mathlib")
set(app "${WORK}/app")

function(must)
    execute_process(COMMAND ${ARGN} RESULT_VARIABLE code OUTPUT_VARIABLE out ERROR_VARIABLE err)
    if(NOT code EQUAL 0)
        message(FATAL_ERROR "失敗: ${ARGN}\n${out}${err}")
    endif()
endfunction()

function(git_commit message)
    must("${GIT}" -C "${lib}" add -A)
    must("${GIT}" -C "${lib}" -c user.name=kirsch -c user.email=kirsch@example.com
         commit --quiet -m "${message}")
endfunction()

# app を実行して、出力が expected であることを確かめる
function(expect_run expected)
    execute_process(
        COMMAND "${KIRSCH}" run
        WORKING_DIRECTORY "${app}"
        RESULT_VARIABLE code
        OUTPUT_VARIABLE out
        ERROR_VARIABLE err
    )
    if(NOT code EQUAL 0 OR NOT out STREQUAL "${expected}")
        message(FATAL_ERROR "`${expected}` のはずが（${code}）`${out}`\n${err}")
    endif()
endfunction()

# --- 依存するパッケージ（git のリポジトリ） -------------------------------------
file(WRITE "${lib}/kirsch.toml" "[package]\nname = \"mathlib\"\nversion = \"0.1.0\"\n")
file(WRITE "${lib}/src/lib.kirsch" "public int answer() => 1;\n")
must("${GIT}" init --quiet "${lib}")
git_commit("v1")
must("${GIT}" -C "${lib}" tag v1)

execute_process(COMMAND "${KIRSCH}" new app WORKING_DIRECTORY "${WORK}" OUTPUT_QUIET)
file(WRITE "${app}/kirsch.toml" "[package]\nname = \"app\"\nversion = \"0.1.0\"\n\n"
                                "[dependencies]\nmathlib = { git = \"${lib}\" }\n")
file(WRITE "${app}/src/main.kirsch" "import mathlib;\n\nvoid main() {\n    println(mathlib.answer());\n}\n")

# 既定のブランチの先頭を取得して、kirsch.lock にコミットを書く
expect_run("1\n")
file(READ "${app}/kirsch.lock" lock)
if(NOT lock MATCHES "name = \"mathlib\"" OR NOT lock MATCHES "commit = \"[0-9a-f]+\"")
    message(FATAL_ERROR "kirsch.lock にコミットがない:\n${lock}")
endif()

# 依存の先が進んでも、kirsch.lock のコミットを使い続ける
file(WRITE "${lib}/src/lib.kirsch" "public int answer() => 2;\n")
git_commit("v2")
expect_run("1\n")

# kirsch.lock を消すと、決め直す
file(REMOVE "${app}/kirsch.lock")
expect_run("2\n")

# tag を指定する（kirsch.toml の指定を変えたら決め直す）
file(WRITE "${app}/kirsch.toml" "[package]\nname = \"app\"\nversion = \"0.1.0\"\n\n"
                                "[dependencies]\nmathlib = { git = \"${lib}\", tag = \"v1\" }\n")
expect_run("1\n")
file(READ "${app}/kirsch.lock" lock)
if(NOT lock MATCHES "tag = \"v1\"")
    message(FATAL_ERROR "kirsch.lock に tag がない:\n${lock}")
endif()

# 取得元がなくなっても、取得済みならビルドできる
file(RENAME "${lib}" "${WORK}/moved")
expect_run("1\n")

# 取得できなければ E0017
file(REMOVE_RECURSE "${app}/target" "${app}/kirsch.lock")
execute_process(
    COMMAND "${KIRSCH}" run
    WORKING_DIRECTORY "${app}"
    RESULT_VARIABLE code
    OUTPUT_VARIABLE out
    ERROR_VARIABLE err
)
if(code EQUAL 0 OR NOT err MATCHES "E0017")
    message(FATAL_ERROR "取得できない依存で E0017 にならなかった（${code}）:\n${err}")
endif()

file(REMOVE_RECURSE "${WORK}")
