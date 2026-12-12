# メッセージの言語（docs/spec.md §11.1 の `[package] lang`）。
#
#   cmake -DKIRX=<kirx の実行ファイル> -DWORK=<作業ディレクトリ> -P lang.cmake
#
# 既定は英語、kirx.toml の lang = "ja" で日本語、環境変数 KIRX_LANG を優先する、
# 正しくない lang は報告する、を確かめる。

cmake_minimum_required(VERSION 3.25)

if(NOT KIRX OR NOT WORK)
    message(FATAL_ERROR "KIRX と WORK を指定する")
endif()

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}/app/src")

function(kirx_run out_code out_text dir)
    execute_process(
        COMMAND "${KIRX}" ${ARGN}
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
    file(WRITE "${WORK}/app/kirx.toml"
        "[package]\nname = \"app\"\nversion = \"0.1.0\"\n${lang_line}\n")
endfunction()

# 型の誤りがあるので、C++ のコンパイラを使う前にエラーで止まる
file(WRITE "${WORK}/app/src/main.kirx" "void main() {\n    int x = \"a\";\n}\n")

# --- 既定は英語 ---------------------------------------------------------------------
unset(ENV{KIRX_LANG})
write_manifest("")
kirx_run(code out "${WORK}/app" build)
expect_contains("既定の言語" "${out}" "mismatched types")

write_manifest("lang = \"en\"")
kirx_run(code out "${WORK}/app" build)
expect_contains("lang = \"en\"" "${out}" "mismatched types")

# --- lang = "ja" -------------------------------------------------------------------
write_manifest("lang = \"ja\"")
kirx_run(code out "${WORK}/app" build)
expect_contains("lang = \"ja\"" "${out}" "型が一致しない")
# プロジェクトの下のディレクトリからでも
kirx_run(code out "${WORK}/app/src" build)
expect_contains("下のディレクトリ" "${out}" "型が一致しない")

# --- KIRX_LANG を優先する ------------------------------------------------------------
set(ENV{KIRX_LANG} "en")
kirx_run(code out "${WORK}/app" build)
expect_contains("KIRX_LANG=en" "${out}" "mismatched types")
unset(ENV{KIRX_LANG})

# --- kirx.toml の誤りも、その言語で報告する ------------------------------------------------
write_manifest("lang = \"ja\"\nedition = 1")
kirx_run(code out "${WORK}/app" build)
expect_contains("kirx.toml の誤り" "${out}" "知らないキー `edition`")

# --- 正しくない lang ----------------------------------------------------------------
write_manifest("lang = \"fr\"")
kirx_run(code out "${WORK}/app" build)
if(code EQUAL 0)
    message(FATAL_ERROR "lang = \"fr\" で成功した")
endif()
expect_contains("正しくない lang" "${out}" "message language `fr` is not supported")

# --- プロジェクトの外は英語 ------------------------------------------------------------
file(WRITE "${WORK}/one.kirx" "void main() {\n    int x = \"a\";\n}\n")
kirx_run(code out "${WORK}" build one.kirx)
expect_contains("プロジェクトの外" "${out}" "mismatched types")

# --- ランタイムのメッセージ（panic） ------------------------------------------------------
file(WRITE "${WORK}/panic.kirx" "void main() {\n    List<int> xs = [];\n    println(xs.pop());\n}\n")
kirx_run(code out "${WORK}" run panic.kirx)
expect_contains("英語の panic" "${out}" "panic: pop from an empty list")
set(ENV{KIRX_LANG} "ja")
kirx_run(code out "${WORK}" run panic.kirx)
expect_contains("日本語の panic" "${out}" "panic: 空のリストから pop しようとした")
unset(ENV{KIRX_LANG})

# アクセスできないコンストラクタの見出し（E0337）。
file(WRITE "${WORK}/constructors.kirx" [=[
class Hidden {
    private Hidden() {}
}

class Base {
    protected Base() {}
}

void main() {
    Hidden h = Hidden();
    Base b = Base();
}
]=])
kirx_run(code out "${WORK}" build constructors.kirx)
expect_contains("英語の private コンストラクタ" "${out}"
    "error[E0337]: the constructor is private, so it cannot be used outside `Hidden`")
expect_contains("英語の protected コンストラクタ" "${out}"
    "error[E0337]: the constructor is protected, so it cannot be used outside `Base`")
set(ENV{KIRX_LANG} "ja")
kirx_run(code out "${WORK}" build constructors.kirx)
expect_contains("日本語の private コンストラクタ" "${out}"
    "error[E0337]: この型のコンストラクタは private なので、`Hidden` の外からは使えない")
expect_contains("日本語の protected コンストラクタ" "${out}"
    "error[E0337]: この型のコンストラクタは protected なので、`Base` の外からは使えない")
unset(ENV{KIRX_LANG})

file(REMOVE_RECURSE "${WORK}")
