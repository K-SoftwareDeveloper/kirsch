# kirsch lsp（docs/tech-stack.md §5.1）。
#
#   cmake -DKIRSCH=<kirsch の実行ファイル> -DWORK=<作業ディレクトリ> -P lsp.cmake
#
# 標準入力に LSP のメッセージを流し、標準出力の応答と終了コードを確かめる。

cmake_minimum_required(VERSION 3.25)

if(NOT KIRSCH OR NOT WORK)
    message(FATAL_ERROR "KIRSCH と WORK を指定する")
endif()

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

# body を Content-Length のヘッダ付きで out_var に足す。
function(lsp_frame out_var body)
    string(LENGTH "${body}" length)
    set(${out_var} "${${out_var}}Content-Length: ${length}\r\n\r\n${body}" PARENT_SCOPE)
endfunction()

# input を標準入力にして kirsch lsp を動かす。
function(kirsch_lsp out_code out_text input)
    file(WRITE "${WORK}/input.txt" "${input}")
    execute_process(
        COMMAND "${KIRSCH}" lsp
        INPUT_FILE "${WORK}/input.txt"
        WORKING_DIRECTORY "${WORK}"
        RESULT_VARIABLE code
        OUTPUT_VARIABLE text
        TIMEOUT 30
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

set(init [=[{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"capabilities":{}}}]=])
set(initialized [=[{"jsonrpc":"2.0","method":"initialized","params":{}}]=])
set(shutdown [=[{"jsonrpc":"2.0","id":2,"method":"shutdown"}]=])
set(exit_msg [=[{"jsonrpc":"2.0","method":"exit"}]=])

# --- initialize → shutdown → exit ---------------------------------------------------
set(input "")
lsp_frame(input "${init}")
lsp_frame(input "${initialized}")
lsp_frame(input "${shutdown}")
lsp_frame(input "${exit_msg}")
kirsch_lsp(code out "${input}")
expect_eq("shutdown の後の exit の終了コード" "${code}" "0")
expect_contains("initialize の応答" "${out}" "Content-Length: ")
expect_contains("initialize の応答" "${out}" [=["positionEncoding":"utf-16"]=])
expect_contains("initialize の応答" "${out}" [=["serverInfo":{"name":"kirsch"]=])
expect_contains("shutdown の応答" "${out}" [=[{"id":2,"jsonrpc":"2.0","result":null}]=])

# --- exit の前に入力が終わる ----------------------------------------------------------
set(input "")
lsp_frame(input "${init}")
kirsch_lsp(code out "${input}")
expect_eq("exit なしで入力が終わったときの終了コード" "${code}" "1")

# --- shutdown なしの exit ------------------------------------------------------------
set(input "")
lsp_frame(input "${init}")
lsp_frame(input "${exit_msg}")
kirsch_lsp(code out "${input}")
expect_eq("shutdown なしの exit の終了コード" "${code}" "1")

# --- 開いたファイルの診断 -------------------------------------------------------------
# ファイルの URI（Windows の D:/work は file:///D:/work）
if(WORK MATCHES "^/")
    set(work_uri "file://${WORK}")
else()
    set(work_uri "file:///${WORK}")
endif()
set(open_msg "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/didOpen\",\"params\":{\"textDocument\":{\"uri\":\"${work_uri}/bad.kirsch\",\"languageId\":\"kirsch\",\"version\":1,\"text\":\"void main() { int x = true; }\\n\"}}}")
set(input "")
lsp_frame(input "${init}")
lsp_frame(input "${initialized}")
lsp_frame(input "${open_msg}")
lsp_frame(input "${shutdown}")
lsp_frame(input "${exit_msg}")
kirsch_lsp(code out "${input}")
expect_eq("診断を送ったあとの終了コード" "${code}" "0")
expect_contains("診断の通知" "${out}" [=["method":"textDocument/publishDiagnostics"]=])
expect_contains("診断の通知" "${out}" "${work_uri}/bad.kirsch")
expect_contains("診断の通知" "${out}" [=["code":"E0303"]=])
