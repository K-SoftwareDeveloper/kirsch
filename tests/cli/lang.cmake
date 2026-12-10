# メッセージの言語（docs/spec.md §11.1 の `[package] lang`）。
#
#   cmake -DKIRSCH=<kirsch の実行ファイル> -DWORK=<作業ディレクトリ> -P lang.cmake
#
# 既定は英語、kirsch.toml の lang = "ja" で日本語、環境変数 KIRSCH_LANG を優先する、
# 正しくない lang は報告する、を確かめる。

cmake_minimum_required(VERSION 3.25)

if(NOT KIRSCH OR NOT WORK)
    message(FATAL_ERROR "KIRSCH と WORK を指定する")
endif()

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}/app/src")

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

function(expect_contains what text part)
    string(FIND "${text}" "${part}" found)
    if(found EQUAL -1)
        message(FATAL_ERROR "${what}: `${part}` が出ていない:\n${text}")
    endif()
endfunction()

function(write_manifest lang_line)
    file(WRITE "${WORK}/app/kirsch.toml"
        "[package]\nname = \"app\"\nversion = \"0.1.0\"\n${lang_line}\n")
endfunction()

# 型の誤りがあるので、C++ のコンパイラを使う前にエラーで止まる
file(WRITE "${WORK}/app/src/main.kirsch" "void main() {\n    int x = \"a\";\n}\n")

# --- 既定は英語 ---------------------------------------------------------------------
unset(ENV{KIRSCH_LANG})
write_manifest("")
kirsch_run(code out "${WORK}/app" build)
expect_contains("既定の言語" "${out}" "mismatched types")

write_manifest("lang = \"en\"")
kirsch_run(code out "${WORK}/app" build)
expect_contains("lang = \"en\"" "${out}" "mismatched types")

# --- lang = "ja" -------------------------------------------------------------------
write_manifest("lang = \"ja\"")
kirsch_run(code out "${WORK}/app" build)
expect_contains("lang = \"ja\"" "${out}" "型が一致しない")
# プロジェクトの下のディレクトリからでも
kirsch_run(code out "${WORK}/app/src" build)
expect_contains("下のディレクトリ" "${out}" "型が一致しない")

# --- KIRSCH_LANG を優先する ------------------------------------------------------------
set(ENV{KIRSCH_LANG} "en")
kirsch_run(code out "${WORK}/app" build)
expect_contains("KIRSCH_LANG=en" "${out}" "mismatched types")
unset(ENV{KIRSCH_LANG})

# --- kirsch.toml の誤りも、その言語で報告する ------------------------------------------------
write_manifest("lang = \"ja\"\nedition = 1")
kirsch_run(code out "${WORK}/app" build)
expect_contains("kirsch.toml の誤り" "${out}" "知らないキー `edition`")

# --- 正しくない lang ----------------------------------------------------------------
write_manifest("lang = \"fr\"")
kirsch_run(code out "${WORK}/app" build)
if(code EQUAL 0)
    message(FATAL_ERROR "lang = \"fr\" で成功した")
endif()
expect_contains("正しくない lang" "${out}" "message language `fr` is not supported")

# --- プロジェクトの外は英語 ------------------------------------------------------------
file(WRITE "${WORK}/one.kirsch" "void main() {\n    int x = \"a\";\n}\n")
kirsch_run(code out "${WORK}" build one.kirsch)
expect_contains("プロジェクトの外" "${out}" "mismatched types")

# --- ランタイムのメッセージ（panic） ------------------------------------------------------
file(WRITE "${WORK}/panic.kirsch" "void main() {\n    List<int> xs = [];\n    println(xs.pop());\n}\n")
kirsch_run(code out "${WORK}" run panic.kirsch)
expect_contains("英語の panic" "${out}" "panic: pop from an empty list")
set(ENV{KIRSCH_LANG} "ja")
kirsch_run(code out "${WORK}" run panic.kirsch)
expect_contains("日本語の panic" "${out}" "panic: 空のリストから pop しようとした")
unset(ENV{KIRSCH_LANG})

file(REMOVE_RECURSE "${WORK}")
