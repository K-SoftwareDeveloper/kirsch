cmake_minimum_required(VERSION 3.25)

project(kirsch
    VERSION 0.3.1
    DESCRIPTION "A programming language that compiles to C++23"
    LANGUAGES CXX
)

# ---------------------------------------------------------------------------
# Options
# ---------------------------------------------------------------------------
option(KIRSCH_ENABLE_SANITIZERS "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(KIRSCH_ENABLE_TSAN "Build with ThreadSanitizer and run the thread tests under it" OFF)
option(KIRSCH_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(KIRSCH_BUILD_TESTS "Build the kirsch tests" ${PROJECT_IS_TOP_LEVEL})

# ---------------------------------------------------------------------------
# Language standard
# ---------------------------------------------------------------------------
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)  # for clangd / clang-tidy

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# Minimum supported compilers (docs/tech-stack.md §2.1).
if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 19)
    message(FATAL_ERROR "kirsch requires Clang 19 or newer (found ${CMAKE_CXX_COMPILER_VERSION})")
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 14)
    message(FATAL_ERROR "kirsch requires GCC 14 or newer (found ${CMAKE_CXX_COMPILER_VERSION})")
elseif(NOT CMAKE_CXX_COMPILER_ID MATCHES "^(Clang|GNU)$")
    message(WARNING "Unsupported compiler: ${CMAKE_CXX_COMPILER_ID}. Clang 19+ or GCC 14+ is expected.")
endif()

# ---------------------------------------------------------------------------
# Shared compile settings
# ---------------------------------------------------------------------------
# Warnings for kirsch's own targets. Link against kirsch::warnings instead of
# applying globally so third-party code is not affected.
add_library(kirsch_warnings INTERFACE)
add_library(kirsch::warnings ALIAS kirsch_warnings)
target_compile_options(kirsch_warnings INTERFACE
    -Wall
    -Wextra
    -Wpedantic
    -Wconversion
    -Wsign-conversion
    -Wshadow
    -Wnon-virtual-dtor
    -Wold-style-cast
    -Woverloaded-virtual
    -Wnull-dereference
    -Wimplicit-fallthrough
    $<$<BOOL:${KIRSCH_WARNINGS_AS_ERRORS}>:-Werror>
)

# Sanitizers apply to everything built in this tree (compiler, runtime, tests).
if(KIRSCH_ENABLE_SANITIZERS)
    set(KIRSCH_SANITIZER_FLAGS
        -fsanitize=address,undefined
        -fno-sanitize-recover=undefined
        -fno-omit-frame-pointer
    )
    add_compile_options(${KIRSCH_SANITIZER_FLAGS})
    add_link_options(${KIRSCH_SANITIZER_FLAGS})
endif()
# ThreadSanitizer（AddressSanitizer とは一緒に使えない）。並行・並列処理のランタイムの単体テストと、
# スレッドを使う .kirsch のスナップショットテスト（生成コードも ThreadSanitizer 付きでコンパイルする。
# tests/snapshot/CMakeLists.txt）でデータ競合を探す
if(KIRSCH_ENABLE_TSAN)
    if(KIRSCH_ENABLE_SANITIZERS)
        message(FATAL_ERROR "KIRSCH_ENABLE_TSAN と KIRSCH_ENABLE_SANITIZERS は一緒に使えない")
    endif()
    add_compile_options(-fsanitize=thread -fno-omit-frame-pointer)
    add_link_options(-fsanitize=thread)
endif()

# ---------------------------------------------------------------------------
# Third-party dependencies (vcpkg manifest: vcpkg.json)
# ---------------------------------------------------------------------------
# Each dependency is looked up with find_package() by the subproject that uses
# it, e.g. find_package(CLI11 CONFIG REQUIRED) in compiler/.

# ---------------------------------------------------------------------------
# Subprojects
# ---------------------------------------------------------------------------
include(GNUInstallDirs)

add_subdirectory(runtime)
add_subdirectory(compiler)

if(KIRSCH_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

message(STATUS "kirsch ${PROJECT_VERSION}: ${CMAKE_BUILD_TYPE}, "
               "${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}, "
               "sanitizers=${KIRSCH_ENABLE_SANITIZERS}")
