# デバッガ（gdb / lldb）で .kirsch の行と変数が見えることを確かめる（docs/debugging.md）。
#
#   cmake -DKIRSCH=<kirsch> -DDEBUGGER=<gdb か lldb のパス> -DWORK=<作業ディレクトリ> -P debugger.cmake
#
# デバッグビルドした実行ファイルで、.kirsch の行にブレークポイントを置き、バックトレースが .kirsch の
# ファイルと行を指すこと、引数・ローカル変数の値が読めることを確かめる。

cmake_minimum_required(VERSION 3.25)

if(NOT KIRSCH OR NOT DEBUGGER OR NOT WORK)
    message(FATAL_ERROR "KIRSCH と DEBUGGER と WORK を指定する")
endif()

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

function(expect_contains what text part)
    string(FIND "${text}" "${part}" found)
    if(found EQUAL -1)
        message(FATAL_ERROR "${what}: `${part}` が出ていない:\n${text}")
    endif()
endfunction()

file(WRITE "${WORK}/prog.kirsch" [=[
int square(int x) {
    int y = x * x;
    return y;
}

void main() {
    int a = 3;
    int b = square(a);
    println(b);
}
]=])
execute_process(
    COMMAND "${KIRSCH}" build prog.kirsch -o prog
    WORKING_DIRECTORY "${WORK}"
    RESULT_VARIABLE code
    ERROR_VARIABLE err
)
if(NOT code EQUAL 0)
    message(FATAL_ERROR "ビルドできない: ${err}")
endif()

get_filename_component(name "${DEBUGGER}" NAME)
if(name MATCHES "lldb")
    set(command "${DEBUGGER}" -b
        -o "breakpoint set --file prog.kirsch --line 3"
        -o run -o bt -o "frame variable" -o kill
        ./prog)
else()
    set(command "${DEBUGGER}" -batch -nx
        -ex "set debuginfod enabled off"
        -ex "break prog.kirsch:3"
        -ex run -ex bt -ex "info args" -ex "info locals" -ex kill
        ./prog)
endif()
execute_process(
    COMMAND ${command}
    WORKING_DIRECTORY "${WORK}"
    OUTPUT_VARIABLE out
    ERROR_VARIABLE out
    TIMEOUT 60
)
# ブレークポイントで止まった関数と、呼び出し元が .kirsch の行を指す
expect_contains("止まった行" "${out}" "prog.kirsch:3")
expect_contains("関数の名前" "${out}" "f_square")
expect_contains("呼び出し元の行" "${out}" "prog.kirsch:8")
# C++ の main は kirsch の main の行を指す
expect_contains("main の行" "${out}" "prog.kirsch:6")
# 引数とローカル変数（C++ の名前は v<番号>_<名前>）
expect_contains("引数" "${out}" "v0_x = 3")
expect_contains("ローカル変数" "${out}" "v1_y = 9")
