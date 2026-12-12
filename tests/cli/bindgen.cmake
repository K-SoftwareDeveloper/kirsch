# kirx bindgen（C のヘッダから extern cpp の宣言を生成する。docs/spec.md §9.4）。
#
#   cmake -DKIRX=<kirx の実行ファイル> -DWORK=<作業ディレクトリ> -P bindgen.cmake
#
# libclang（実行時に読み込む）が要る。C のヘッダとその実装（src/ の .c 相当の .cpp）を持つ
# プロジェクトで、生成した宣言を使うプログラムを動かす。--prefix・--allow・--import も確かめる。
# --vk-xml（Vulkan の仕様の XML）は、Vulkan に似せた小さなヘッダと vk.xml で確かめる。

cmake_minimum_required(VERSION 3.25)

if(NOT KIRX OR NOT WORK)
    message(FATAL_ERROR "KIRX と WORK を指定する")
endif()

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
set(app "${WORK}/app")

function(kirx_run out_code out_stdout out_stderr dir)
    execute_process(
        COMMAND "${KIRX}" ${ARGN}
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

kirx_run(code out err "${WORK}" new app)
expect_eq("kirx new の終了コード" "${code}" "0")

file(WRITE "${app}/src/shapes.h" [=[
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define SHAPES_MAX 16
#define SHAPES_NAME "shapes"
#define SHAPES_ALL (~0U)
static const uint64_t SHAPES_HIGH_BIT = 1ULL << 40;
typedef enum ShapesKind { SHAPES_KIND_CIRCLE = 0, SHAPES_KIND_SQUARE = 1 } ShapesKind;
typedef struct ShapesSize { float width; float height; } ShapesSize;
typedef struct ShapesExtension { void* next; uint64_t flags; } ShapesExtension;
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
ShapesExtension
SHAPES_HIGH_BIT
]=])

# --- 生成する -------------------------------------------------------------------
kirx_run(code out err "${app}" bindgen src/shapes.h --prefix shapes --prefix SHAPES
           --allow allow.txt --import "shapes.h" -o src/shapes.kirx)
expect_eq("kirx bindgen の終了コード（${err}）" "${code}" "0")
file(READ "${app}/src/shapes.kirx" generated)
expect_contains("生成した宣言" "${generated}" "import cpp \"shapes.h\";")
expect_contains("生成した宣言" "${generated}" "public const i32 SHAPES_MAX;")
expect_contains("生成した宣言" "${generated}" "public const string SHAPES_NAME;")
expect_contains("生成した宣言" "${generated}" "public const u32 SHAPES_ALL;")
expect_contains("生成した宣言" "${generated}" "public const u32 SHAPES_KIND_SQUARE;")
expect_contains("生成した宣言" "${generated}" "f32[2] origin;")
expect_contains("明示された型" "${generated}" "public struct ShapesExtension")
expect_contains("明示されたスカラー定数" "${generated}" "public const u64 SHAPES_HIGH_BIT;")
expect_contains("生成した宣言" "${generated}" "public i32 shapes_label_length(string label);")
expect_contains("生成した宣言" "${generated}"
                "extern fn(*const ShapesShape, i32) visitor")
# --allow にない関数と、--prefix の外の関数は生成しない
expect_not_contains("生成した宣言" "${generated}" "shapes_internal_helper")
expect_not_contains("生成した宣言" "${generated}" "other_library_function")

# 標準出力にも書ける
kirx_run(code out err "${app}" bindgen src/shapes.h --prefix shapes --allow allow.txt)
expect_eq("標準出力に書く kirx bindgen の終了コード（${err}）" "${code}" "0")
expect_contains("標準出力" "${out}" "public f32 shapes_area(*const ShapesShape shape);")

# 読めないヘッダ
kirx_run(code out err "${app}" bindgen src/no_such.h)
expect_eq("ないヘッダの kirx bindgen の終了コード" "${code}" "1")

# --- 生成した宣言を使う ---------------------------------------------------------
file(WRITE "${app}/src/main.kirx" [=[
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
kirx_run(code out err "${app}" run)
expect_eq("生成した宣言を使うプログラムの終了コード（${err}）" "${code}" "0")
expect_eq("生成した宣言を使うプログラムの出力" "${out}"
          "16\nshapes\n4294967295\n5\n6.0\n3.0\nvisit 0: 2.0\nvisit 1: 2.0\n2.0\n")

# --- --vk-xml: Vulkan の仕様の XML の情報も使う -----------------------------------
file(WRITE "${app}/src/vkfake.h" [=[
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef enum VkResult { VK_SUCCESS = 0, VK_INCOMPLETE = 5, VK_ERROR_FAKE = -1 } VkResult;
typedef enum VkStructureType {
    VK_STRUCTURE_TYPE_THING_INFO = 7,
    VK_STRUCTURE_TYPE_OTHER_INFO = 8
} VkStructureType;
typedef struct VkDevice_T* VkDevice;
typedef struct VkBlob_T* VkBlob;
typedef struct VkThingInfo { VkStructureType sType; const void* pNext; uint32_t size; } VkThingInfo;
typedef struct VkThing { VkStructureType sType; uint32_t id; } VkThing;
VkResult vkCreateThing(VkDevice device, const VkThingInfo* pInfo, const void* pAllocator, VkThing* pThing);
VkResult vkEnumerateThings(VkDevice device, uint32_t* pThingCount, VkThing* pThings);
void vkGetValues(uint32_t* pValueCount, uint32_t* pValues);
uint32_t vkSumThings(VkDevice device, uint32_t thingCount, const VkThing* pThings, const uint32_t* pWeights);
void vkDestroyBlob(VkDevice device, VkBlob blob, const void* pAllocator);
#ifdef __cplusplus
}
#endif
]=])
file(WRITE "${app}/src/vkfake.cpp" [=[
#include "vkfake.h"
extern "C" {
VkResult vkCreateThing(VkDevice, const VkThingInfo* pInfo, const void* pAllocator, VkThing* pThing) {
    if (pAllocator != nullptr) {
        return VK_ERROR_FAKE;
    }
    pThing->id = static_cast<uint32_t>(pInfo->sType) * 10 + pInfo->size;
    return VK_SUCCESS;
}
// 1 回目は 2 個と答え、書き込むときには 3 個に増えている（VK_INCOMPLETE で呼び直させる）
static uint32_t g_things = 2;
VkResult vkEnumerateThings(VkDevice, uint32_t* pThingCount, VkThing* pThings) {
    if (pThings == nullptr) {
        *pThingCount = g_things;
        return VK_SUCCESS;
    }
    VkResult result = VK_SUCCESS;
    if (g_things == 2) {
        g_things = 3;
        result = VK_INCOMPLETE;
    }
    for (uint32_t i = 0; i < *pThingCount; ++i) {
        // 出力の struct の sType は呼ぶ側が入れておく
        pThings[i].id = pThings[i].sType == VK_STRUCTURE_TYPE_OTHER_INFO ? 100 + i : 0;
    }
    return result;
}
void vkGetValues(uint32_t* pValueCount, uint32_t* pValues) {
    if (pValues == nullptr) {
        *pValueCount = 4;
        return;
    }
    *pValueCount = 2; // 2 回目に減ることもある
    pValues[0] = 5;
    pValues[1] = 6;
}
uint32_t vkSumThings(VkDevice, uint32_t thingCount, const VkThing* pThings, const uint32_t* pWeights) {
    uint32_t sum = 0;
    for (uint32_t i = 0; i < thingCount; ++i) {
        sum += pThings[i].id * pWeights[i];
    }
    return sum;
}
void vkDestroyBlob(VkDevice, VkBlob, const void*) {}
}
]=])
file(WRITE "${app}/vk.xml" [=[
<?xml version="1.0" encoding="UTF-8"?>
<registry>
    <types>
        <type category="struct" name="VkThingInfo">
            <member values="VK_STRUCTURE_TYPE_THING_INFO"><type>VkStructureType</type> <name>sType</name></member>
            <member optional="true">const <type>void</type>* <name>pNext</name></member>
            <member><type>uint32_t</type> <name>size</name></member>
        </type>
        <type category="struct" name="VkThing" returnedonly="true">
            <member values="VK_STRUCTURE_TYPE_OTHER_INFO"><type>VkStructureType</type> <name>sType</name></member>
            <member><type>uint32_t</type> <name>id</name></member>
        </type>
    </types>
    <commands>
        <command>
            <proto><type>VkResult</type> <name>vkCreateThing</name></proto>
            <param><type>VkDevice</type> <name>device</name></param>
            <param>const <type>VkThingInfo</type>* <name>pInfo</name></param>
            <param optional="true">const <type>void</type>* <name>pAllocator</name></param>
            <param><type>VkThing</type>* <name>pThing</name></param>
        </command>
        <command>
            <proto><type>VkResult</type> <name>vkEnumerateThings</name></proto>
            <param><type>VkDevice</type> <name>device</name></param>
            <param optional="false,true"><type>uint32_t</type>* <name>pThingCount</name></param>
            <param optional="true" len="pThingCount"><type>VkThing</type>* <name>pThings</name></param>
        </command>
        <command>
            <proto><type>void</type> <name>vkGetValues</name></proto>
            <param optional="false,true"><type>uint32_t</type>* <name>pValueCount</name></param>
            <param optional="true" len="pValueCount"><type>uint32_t</type>* <name>pValues</name></param>
        </command>
        <command>
            <proto><type>uint32_t</type> <name>vkSumThings</name></proto>
            <param><type>VkDevice</type> <name>device</name></param>
            <param><type>uint32_t</type> <name>thingCount</name></param>
            <param len="thingCount">const <type>VkThing</type>* <name>pThings</name></param>
            <param len="thingCount">const <type>uint32_t</type>* <name>pWeights</name></param>
        </command>
        <command>
            <proto><type>void</type> <name>vkDestroyBlob</name></proto>
            <param><type>VkDevice</type> <name>device</name></param>
            <param optional="true"><type>VkBlob</type> <name>blob</name></param>
            <param optional="true">const <type>void</type>* <name>pAllocator</name></param>
        </command>
    </commands>
</registry>
]=])
kirx_run(code out err "${app}" bindgen src/vkfake.h --prefix vk --vk-xml vk.xml
           --import "vkfake.h" -o src/vkfake.kirx)
expect_eq("--vk-xml の kirx bindgen の終了コード（${err}）" "${code}" "0")
file(READ "${app}/src/vkfake.kirx" generated)
expect_contains("--vk-xml" "${generated}" "from src/vkfake.h and vk.xml.")
# sType の決まった値はデフォルト値にする
expect_contains("--vk-xml" "${generated}" "u32 sType = VK_STRUCTURE_TYPE_THING_INFO;")
# 末尾の省略できる引数はデフォルト引数にする（ハンドルの blob は省略させない）
expect_contains("--vk-xml" "${generated}"
                "public void vkDestroyBlob(*VkDevice_T device, *VkBlob_T blob, *const void pAllocator = null);")
expect_contains("--vk-xml" "${generated}"
                "*u32 pThingCount, *VkThing pThings = null);")
# 末尾でない省略できる引数は、デフォルト引数にできない
expect_contains("--vk-xml" "${generated}"
                "*const VkThingInfo pInfo, *const void pAllocator, *VkThing pThing);")
# 配列の長さから、List を返す・受け取るラッパーを作る
expect_contains("--vk-xml" "${generated}"
                "public unsafe Result<List<VkThing>, i32> vkEnumerateThingsList(*VkDevice_T device) {")
expect_contains("--vk-xml" "${generated}" "public unsafe List<u32> vkGetValuesList() {")
expect_contains("--vk-xml" "${generated}"
                "public unsafe u32 vkSumThingsList(*VkDevice_T device, List<VkThing> pThings, List<u32> pWeights) {")
expect_not_contains("--vk-xml" "${generated}" "vkCreateThingList")

file(WRITE "${app}/src/main.kirx" [=[
import vkfake;

void main() {
    vkfake.VkThingInfo info = vkfake.VkThingInfo{size: 4};
    println(info.sType);
    unsafe {
        vkfake.VkThing thing = vkfake.VkThing{};
        println(vkfake.vkCreateThing(null, &info, null, &thing));
        println(thing.id);
        List<vkfake.VkThing> things = vkfake.vkEnumerateThingsList(null).unwrap();
        println(things.len);
        println(things[2].id);
        List<u32> values = vkfake.vkGetValuesList();
        println(values.len);
        println(values[1]);
        println(vkfake.vkSumThingsList(null, things, [1u32, 2u32, 3u32]));
        vkfake.vkDestroyBlob(null, null);
        // 長さの違う List は panic
        vkfake.vkSumThingsList(null, things, [1u32]);
    }
}
]=])
kirx_run(code out err "${app}" run)
expect_eq("--vk-xml の宣言を使うプログラムの終了コード（${err}）" "${code}" "101")
expect_eq("--vk-xml の宣言を使うプログラムの出力" "${out}" "7\n0\n74\n3\n102\n2\n6\n608\n")
expect_contains("長さの違う List" "${err}"
                "vkSumThingsList: `pThings` and `pWeights` have different lengths")

# 読めない vk.xml
file(WRITE "${app}/broken.xml" "<registry>")
kirx_run(code out err "${app}" bindgen src/vkfake.h --prefix vk --vk-xml broken.xml)
expect_eq("壊れた vk.xml の kirx bindgen の終了コード" "${code}" "1")
expect_contains("壊れた vk.xml" "${err}" "broken.xml")
kirx_run(code out err "${app}" bindgen src/vkfake.h --prefix vk --vk-xml no_such.xml)
expect_eq("ない vk.xml の kirx bindgen の終了コード" "${code}" "1")
