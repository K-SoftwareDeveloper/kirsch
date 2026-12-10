# kirsch fmt（docs/spec.md §11.3）。
#
#   cmake -DKIRSCH=<kirsch の実行ファイル> -DWORK=<作業ディレクトリ> -P fmt.cmake
#
# --check（書き換えない・終了コード）、ファイルを渡して整形、プロジェクトの src/ をすべて整形、
# エラーのあるファイルは書き換えない、を確かめる。

cmake_minimum_required(VERSION 3.25)

if(NOT KIRSCH OR NOT WORK)
    message(FATAL_ERROR "KIRSCH と WORK を指定する")
endif()

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

function(kirsch_run out_code out_text dir)
    execute_process(
        COMMAND "${KIRSCH}" ${ARGN}
        WORKING_DIRECTORY "${dir}"
        RESULT_VARIABLE code
        OUTPUT_VARIABLE text
        ERROR_VARIABLE text
    )
    set(${out_code} "${code}" PARENT_SCOPE)
    set(${out_text} "${text}" PARENT_SCOPE)
endfunction()

function(expect_eq what actual expected)
    if(NOT "${actual}" STREQUAL "${expected}")
        message(FATAL_ERROR "${what}: `${expected}` のはずが `${actual}`")
    endif()
endfunction()

function(expect_contains what text part)
    string(FIND "${text}" "${part}" found)
    if(found EQUAL -1)
        message(FATAL_ERROR "${what}: `${part}` が出ていない:\n${text}")
    endif()
endfunction()

set(messy "void main(){\nprintln( 1+2 );\n}\n")
set(formatted "void main() {\n    println(1 + 2);\n}\n")

# --- ファイルを渡す ----------------------------------------------------------------
file(WRITE "${WORK}/a.kirsch" "${messy}")
kirsch_run(code out "${WORK}" fmt --check a.kirsch)
expect_eq("--check で整形されていないときの終了コード" "${code}" "1")
expect_contains("--check の報告" "${out}" "E0019")
file(READ "${WORK}/a.kirsch" text)
expect_eq("--check は書き換えない" "${text}" "${messy}")

kirsch_run(code out "${WORK}" fmt a.kirsch)
expect_eq("整形の終了コード（${out}）" "${code}" "0")
expect_contains("整形の報告" "${out}" "a.kirsch を整形した")
file(READ "${WORK}/a.kirsch" text)
expect_eq("整形した結果" "${text}" "${formatted}")

kirsch_run(code out "${WORK}" fmt --check a.kirsch)
expect_eq("整形済みの --check（${out}）" "${code}" "0")

# エラーのあるファイルは書き換えない
set(broken "void main( {\n")
file(WRITE "${WORK}/broken.kirsch" "${broken}")
kirsch_run(code out "${WORK}" fmt broken.kirsch)
expect_eq("構文エラーの終了コード" "${code}" "1")
file(READ "${WORK}/broken.kirsch" text)
expect_eq("構文エラーのファイルは書き換えない" "${text}" "${broken}")

# --- プロジェクト ------------------------------------------------------------------
kirsch_run(code out "${WORK}" new app)
expect_eq("kirsch new" "${code}" "0")
# kirsch new が作ったファイルは整形済み
kirsch_run(code out "${WORK}/app" fmt --check)
expect_eq("kirsch new のファイルの --check（${out}）" "${code}" "0")

file(MAKE_DIRECTORY "${WORK}/app/src/util")
file(WRITE "${WORK}/app/src/util/m.kirsch" "public int f( )=>1;\n")
kirsch_run(code out "${WORK}/app/src" fmt)
expect_eq("プロジェクトの整形（${out}）" "${code}" "0")
file(READ "${WORK}/app/src/util/m.kirsch" text)
expect_eq("プロジェクトのファイルの整形" "${text}" "public int f() => 1;\n")
