# kirsch コマンドでプロジェクトを作り、ビルドして実行する（docs/spec.md §11）。
#
#   cmake -DKIRSCH=<kirsch の実行ファイル> -DWORK=<作業ディレクトリ> -P project.cmake
#
# kirsch new → kirsch run（終了コード、サブディレクトリから）→ kirsch build --release
# （オーバーフローはラップアラウンド）→ 変更なしでもう一度ビルド、を確かめる。

cmake_minimum_required(VERSION 3.25)

if(NOT KIRSCH OR NOT WORK)
    message(FATAL_ERROR "KIRSCH と WORK を指定する")
endif()

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
set(app "${WORK}/app")

# 実行して、終了コードと出力を変数に入れる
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

# --- kirsch new ---------------------------------------------------------------
kirsch_run(code out err "${WORK}" new app)
expect_eq("kirsch new の終了コード" "${code}" "0")
foreach(file kirsch.toml src/main.kirsch .gitignore)
    if(NOT EXISTS "${app}/${file}")
        message(FATAL_ERROR "kirsch new が ${file} を作っていない")
    endif()
endforeach()

# 作ったばかりのプロジェクトはそのまま実行できる
kirsch_run(code out err "${app}" run)
expect_eq("Hello, world! の終了コード（${err}）" "${code}" "0")
expect_eq("Hello, world! の出力" "${out}" "Hello, world!\n")
# 実行ファイルの拡張子（Windows では .exe）
set(exe "")
if(CMAKE_HOST_WIN32)
    set(exe ".exe")
endif()
if(NOT EXISTS "${app}/target/debug/app${exe}")
    message(FATAL_ERROR "target/debug/app${exe} がない")
endif()

# 空でないディレクトリには作らない
kirsch_run(code out err "${WORK}" new app)
expect_eq("空でないディレクトリへの kirsch new" "${code}" "1")

# --- モジュールに分ける・終了コード・サブディレクトリから ---------------------------
file(MAKE_DIRECTORY "${app}/src/math")
file(WRITE "${app}/src/math/ops.kirsch" "public int add(int a, int b) => a + b;\n")
file(WRITE "${app}/src/main.kirsch" [=[
import math.ops;

int main() {
    int big = 2147483647;
    big = ops.add(big, 1);
    println(big);
    return 3;
}
]=])
# デバッグビルドでは、オーバーフローで panic する
kirsch_run(code out err "${app}/src/math" run)
if(code EQUAL 0 OR code EQUAL 3)
    message(FATAL_ERROR "デバッグビルドでオーバーフローが panic しなかった（${code}）")
endif()

# --release ではラップアラウンドする。main の戻り値が終了コード
kirsch_run(code out err "${app}/src/math" run --release)
expect_eq("kirsch run --release の終了コード（${err}）" "${code}" "3")
expect_eq("kirsch run --release の出力" "${out}" "-2147483648\n")

kirsch_run(code out err "${app}" build --release)
expect_eq("kirsch build --release の終了コード（${err}）" "${code}" "0")
execute_process(COMMAND "${app}/target/release/app${exe}" RESULT_VARIABLE code OUTPUT_VARIABLE out)
expect_eq("target/release/app の終了コード" "${code}" "3")

# --- 変更がなければ C++ に変換し直さない ----------------------------------------
file(TIMESTAMP "${app}/target/gen/main.cpp" before "%s")
file(TIMESTAMP "${app}/target/kirsch-state.txt" state_before "%s")
execute_process(COMMAND "${CMAKE_COMMAND}" -E sleep 1.1)
kirsch_run(code out err "${app}" build)
expect_eq("2 回目の kirsch build の終了コード（${err}）" "${code}" "0")
file(TIMESTAMP "${app}/target/gen/main.cpp" after "%s")
file(TIMESTAMP "${app}/target/kirsch-state.txt" state_after "%s")
expect_eq("変更なしのビルドでの gen/main.cpp の更新時刻" "${after}" "${before}")
expect_eq("変更なしのビルドでの kirsch-state.txt の更新時刻" "${state_after}" "${state_before}")

# モジュールを消すと、生成した C++ も消える
file(REMOVE "${app}/src/math/ops.kirsch")
file(WRITE "${app}/src/main.kirsch" "void main() {\n    println(\"only main\");\n}\n")
kirsch_run(code out err "${app}" run)
expect_eq("モジュールを消した後の出力（${err}）" "${out}" "only main\n")
if(EXISTS "${app}/target/gen/math/ops.cpp")
    message(FATAL_ERROR "消したモジュールの target/gen/math/ops.cpp が残っている")
endif()

# --- エラー ------------------------------------------------------------------
# プロジェクトの外では、ファイルを渡さないとビルドできない
kirsch_run(code out err "${WORK}" build)
expect_eq("プロジェクトの外での kirsch build" "${code}" "1")
if(NOT err MATCHES "E0011")
    message(FATAL_ERROR "E0011 が報告されていない: ${err}")
endif()

file(REMOVE_RECURSE "${WORK}")
