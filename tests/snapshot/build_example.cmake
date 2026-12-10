# サンプルのプロジェクトをビルドできることを確かめる（実行はしない）。
#
#   cmake -DKIRSCH=<kirsch> -DPROJECT=<プロジェクト> -DWORK=<作業ディレクトリ> -P build_example.cmake
#
# リポジトリを汚さないように、作業ディレクトリに写してからビルドする。

cmake_minimum_required(VERSION 3.25)

if(NOT KIRSCH OR NOT PROJECT OR NOT WORK)
    message(FATAL_ERROR "KIRSCH・PROJECT・WORK を指定する")
endif()

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
file(COPY "${PROJECT}/" DESTINATION "${WORK}" PATTERN "target" EXCLUDE)
execute_process(
    COMMAND "${KIRSCH}" build
    WORKING_DIRECTORY "${WORK}"
    RESULT_VARIABLE code
    OUTPUT_VARIABLE out
    ERROR_VARIABLE err
)
if(NOT code EQUAL 0)
    message(FATAL_ERROR "${PROJECT} をビルドできない（終了コード ${code}）:\n${out}${err}")
endif()
