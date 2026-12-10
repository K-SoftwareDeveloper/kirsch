# kirsch bindgen（C のヘッダから extern cpp の宣言を生成する。docs/spec.md §9.4）。
#
#   cmake -DKIRSCH=<kirsch の実行ファイル> -DWORK=<作業ディレクトリ> -P bindgen.cmake
#
# libclang（実行時に読み込む）が要る。C のヘッダとその実装（src/ の .c 相当の .cpp）を持つ
# プロジェクトで、生成した宣言を使うプログラムを動かす。--prefix・--allow・--import も確かめる。

cmake_minimum_required(VERSION 3.25)

if(NOT KIRSCH OR NOT WORK)
    message(FATAL_ERROR "KIRSCH と WORK を指定する")
endif()

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
set(app "${WORK}/app")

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

function(expect_not_contains what text part)
    string(FIND "${text}" "${part}" at)
    if(NOT at EQUAL -1)
        message(FATAL_ERROR "${what}: `${part}` が含まれている:\n${text}")
    endif()
endfunction()

kirsch_run(code out err "${WORK}" new app)
expect_eq("kirsch new の終了コード" "${code}" "0")

file(WRITE "${app}/src/shapes.h" [=[
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define SHAPES_MAX 16
#define SHAPES_NAME "shapes"
#define SHAPES_ALL (~0U)
typedef enum ShapesKind { SHAPES_KIND_CIRCLE = 0, SHAPES_KIND_SQUARE = 1 } ShapesKind;
typedef struct ShapesSize { float width; float height; } ShapesSize;
typedef struct ShapesShape {
    ShapesKind kind;
    ShapesSize size;
    float origin[2];
    const char* label;
} ShapesShape;
typedef void (*ShapesVisitor)(const ShapesShape* shape, int index);
float shapes_area(const ShapesShape* shape);
int shapes_label_length(const char* label);
void shapes_visit(const ShapesShape* shapes, int count, ShapesVisitor visitor);
void shapes_internal_helper(void);
int other_library_function(void);
#ifdef __cplusplus
}
#endif
]=])
file(WRITE "${app}/src/shapes.cpp" [=[
#include "shapes.h"
#include <cstring>
extern "C" {
float shapes_area(const ShapesShape* shape) {
    const float w = shape->size.width;
    const float h = shape->size.height;
    return shape->kind == SHAPES_KIND_SQUARE ? w * h : 3.0f * w * w / 4.0f;
}
int shapes_label_length(const char* label) { return static_cast<int>(std::strlen(label)); }
void shapes_visit(const ShapesShape* shapes, int count, ShapesVisitor visitor) {
    for (int i = 0; i < count; ++i) {
        visitor(&shapes[i], i);
    }
}
void shapes_internal_helper(void) {}
int other_library_function(void) { return 0; }
}
]=])
file(WRITE "${app}/allow.txt" [=[
# 使う関数（ほかは生成しない）
shapes_area
shapes_label_length
shapes_visit
]=])

# --- 生成する -------------------------------------------------------------------
kirsch_run(code out err "${app}" bindgen src/shapes.h --prefix shapes --prefix SHAPES
           --allow allow.txt --import "shapes.h" -o src/shapes.kirsch)
expect_eq("kirsch bindgen の終了コード（${err}）" "${code}" "0")
file(READ "${app}/src/shapes.kirsch" generated)
expect_contains("生成した宣言" "${generated}" "import cpp \"shapes.h\";")
expect_contains("生成した宣言" "${generated}" "public const i32 SHAPES_MAX;")
expect_contains("生成した宣言" "${generated}" "public const string SHAPES_NAME;")
expect_contains("生成した宣言" "${generated}" "public const u32 SHAPES_ALL;")
expect_contains("生成した宣言" "${generated}" "public const u32 SHAPES_KIND_SQUARE;")
expect_contains("生成した宣言" "${generated}" "f32[2] origin;")
expect_contains("生成した宣言" "${generated}" "public i32 shapes_label_length(string label);")
expect_contains("生成した宣言" "${generated}"
                "extern fn(*const ShapesShape, i32) visitor")
# --allow にない関数と、--prefix の外の関数は生成しない
expect_not_contains("生成した宣言" "${generated}" "shapes_internal_helper")
expect_not_contains("生成した宣言" "${generated}" "other_library_function")

# 標準出力にも書ける
kirsch_run(code out err "${app}" bindgen src/shapes.h --prefix shapes --allow allow.txt)
expect_eq("標準出力に書く kirsch bindgen の終了コード（${err}）" "${code}" "0")
expect_contains("標準出力" "${out}" "public f32 shapes_area(*const ShapesShape shape);")

# 読めないヘッダ
kirsch_run(code out err "${app}" bindgen src/no_such.h)
expect_eq("ないヘッダの kirsch bindgen の終了コード" "${code}" "1")

# --- 生成した宣言を使う ---------------------------------------------------------
file(WRITE "${app}/src/main.kirsch" [=[
import shapes;

// C から呼ばれる関数
void visit(*const shapes.ShapesShape shape, i32 index) {
    unsafe {
        println("visit {index}: {(*shape).size.width}");
    }
}

void main() {
    println(shapes.SHAPES_MAX);
    println(shapes.SHAPES_NAME);
    println(shapes.SHAPES_ALL);
    List<u8> label = "box".c_bytes();
    List<shapes.ShapesShape> list = [
        shapes.ShapesShape{
            kind: shapes.SHAPES_KIND_SQUARE,
            size: shapes.ShapesSize{width: 2.0, height: 3.0},
            origin: [1.0, 2.0],
        },
        shapes.ShapesShape{kind: shapes.SHAPES_KIND_CIRCLE, size: shapes.ShapesSize{width: 2.0}},
    ];
    println(shapes.shapes_label_length("hello"));
    unsafe {
        println(shapes.shapes_area(list.as_ptr()));
        println(shapes.shapes_area(list.as_ptr() + 1));
        shapes.shapes_visit(list.as_ptr(), 2, visit);
    }
    println(list[0].origin[1]);
}
]=])
kirsch_run(code out err "${app}" run)
expect_eq("生成した宣言を使うプログラムの終了コード（${err}）" "${code}" "0")
expect_eq("生成した宣言を使うプログラムの出力" "${out}"
          "16\nshapes\n4294967295\n5\n6.0\n3.0\nvisit 0: 2.0\nvisit 1: 2.0\n2.0\n")
