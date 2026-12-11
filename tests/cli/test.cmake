# kirsch test（std.test のテストを走らせる。docs/spec.md §11, §12.5）。
#
#   cmake -DKIRSCH=<kirsch の実行ファイル> -DWORK=<作業ディレクトリ> -P test.cmake
#
# .kirsch ファイル 1 つのテスト（成功・失敗・panic・名前で絞る）と、プロジェクトのテスト
# （import されていない src/ のファイルのテストも走る）を確かめる。

cmake_minimum_required(VERSION 3.25)

if(NOT KIRSCH OR NOT WORK)
    message(FATAL_ERROR "KIRSCH と WORK を指定する")
endif()

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

function(kirsch_run out_code out_stdout dir)
    execute_process(
        COMMAND "${KIRSCH}" ${ARGN}
        WORKING_DIRECTORY "${dir}"
        RESULT_VARIABLE code
        OUTPUT_VARIABLE stdout
        ERROR_VARIABLE stdout
    )
    set(${out_code} "${code}" PARENT_SCOPE)
    set(${out_stdout} "${stdout}" PARENT_SCOPE)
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

function(expect_not_contains what text part)
    string(FIND "${text}" "${part}" found)
    if(NOT found EQUAL -1)
        message(FATAL_ERROR "${what}: `${part}` が出ている:\n${text}")
    endif()
endfunction()

# --- .kirsch ファイル 1 つ -----------------------------------------------------------
file(WRITE "${WORK}/calc.kirsch" [=[
import std.test;

int add(int a, int b) => a + b;

void test_add() {
    test.assert_eq(add(1, 2), 3);
    i64 big = 5;
    test.assert_eq(big, 5);
    test.assert_ne("a", "b");
}

void test_wrong() {
    test.assert_eq(add(2, 2), 5);
}

void test_panic() {
    List<int> xs = [];
    println("before");
    xs.pop();
}

void test_after_failures() {
    test.assert(true);
}

// テストでない関数（引数がある）
void test_helper(int x) {
    test.fail("呼ばれないはず");
}
]=])
kirsch_run(code out "${WORK}" test calc.kirsch)
expect_eq("失敗があるときの終了コード（${out}）" "${code}" "1")
expect_contains("成功" "${out}" "test test_add ... ok")
expect_contains("失敗" "${out}" "test test_wrong ... 失敗")
expect_contains("assert_eq の説明" "${out}" "assert_eq が失敗した（等しくない）\n  左: 4\n  右: 5")
expect_contains("失敗の位置" "${out}" "calc.kirsch:13")
expect_contains("panic したテスト" "${out}" "test test_panic ... 失敗")
expect_contains("panic したテストの出力" "${out}" "before\npanic: 空のリストから pop しようとした")
expect_contains("失敗の後のテストも走る" "${out}" "test test_after_failures ... ok")
expect_contains("結果" "${out}" "結果: 2 個成功、2 個失敗")
expect_not_contains("引数のある関数はテストではない" "${out}" "test_helper")

# 名前で絞る
kirsch_run(code out "${WORK}" test calc.kirsch add)
expect_eq("絞ったときの終了コード（${out}）" "${code}" "0")
expect_contains("絞ったとき" "${out}" "1 個のテストを走らせる")

# テストのないファイル（main がなくてもよい）
file(WRITE "${WORK}/empty.kirsch" "int f() => 1;\n")
kirsch_run(code out "${WORK}" test empty.kirsch)
expect_eq("テストがないときの終了コード（${out}）" "${code}" "0")
expect_contains("テストがない" "${out}" "テストがない")

# コンパイルエラー
file(WRITE "${WORK}/broken.kirsch" "void test_x() { int a = \"s\"; }\n")
kirsch_run(code out "${WORK}" test broken.kirsch)
expect_eq("コンパイルエラーの終了コード" "${code}" "1")
expect_contains("コンパイルエラー" "${out}" "E0303")

# --- プロジェクト ------------------------------------------------------------------
kirsch_run(code out "${WORK}" new app)
expect_eq("kirsch new" "${code}" "0")
set(app "${WORK}/app")
file(MAKE_DIRECTORY "${app}/src/geo")
file(WRITE "${app}/src/geo/vec.kirsch" [=[
import std.test;

public int dot(int a, int b) => a * b;

void test_dot() {
    test.assert_eq(dot(2, 3), 6);
}
]=])
# main.kirsch から import されていないファイルのテストも走る
file(WRITE "${app}/src/vec_test.kirsch" [=[
import std.test;
import geo.vec;

void test_uses_vec() {
    test.assert_eq(vec.dot(1, 1), 1);
}
]=])
kirsch_run(code out "${app}" test)
expect_eq("プロジェクトのテストの終了コード（${out}）" "${code}" "0")
expect_contains("モジュールのテスト" "${out}" "test geo.vec.test_dot ... ok")
expect_contains("import されていないファイルのテスト" "${out}" "test vec_test.test_uses_vec ... ok")
set(exe "")
if(CMAKE_HOST_WIN32)
    set(exe ".exe")
endif()
if(NOT EXISTS "${app}/target/test/debug/app${exe}")
    message(FATAL_ERROR "target/test/debug/app${exe} がない")
endif()

# kirsch test の後でも、普段のビルドは main を走らせる
kirsch_run(code out "${app}" run)
expect_eq("kirsch run の終了コード（${out}）" "${code}" "0")
expect_contains("kirsch run" "${out}" "Hello, world!")

# テストを変えたら作り直す
file(WRITE "${app}/src/vec_test.kirsch" [=[
import std.test;

void test_changed() {
    test.assert(1 + 1 == 3);
}
]=])
kirsch_run(code out "${app}" test)
expect_eq("変えた後の終了コード（${out}）" "${code}" "1")
expect_contains("assert の説明" "${out}" "assert が失敗した")
