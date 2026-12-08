# Catch2 による単体テスト（docs/tech-stack.md §2.5）

find_package(Catch2 3 CONFIG REQUIRED)
include(Catch)

# テストのソースを追加したらここに書き足す
add_executable(kirsch_unit_tests
    arena_test.cpp
    ast_test.cpp
    diag_test.cpp
    kir_test.cpp
    lexer_test.cpp
    parser_test.cpp
    sema_test.cpp
    sema_type_test.cpp
    snapshot_expectation_test.cpp
    source_manager_test.cpp
    version_test.cpp
)

target_link_libraries(kirsch_unit_tests PRIVATE
    Catch2::Catch2WithMain
    kirsch::ast
    kirsch::diag
    kirsch::kir
    kirsch::lexer
    kirsch::parser
    kirsch::sema
    kirsch::snapshot
    kirsch::source
    kirsch::version
    kirsch::warnings
)

# 生成された version.hpp の値と比べるため、CMake 側のバージョンを渡す
target_compile_definitions(kirsch_unit_tests PRIVATE
    KIRSCH_EXPECTED_VERSION="${PROJECT_VERSION}"
)

# TEST_CASE ごとに CTest のテストとして登録する
catch_discover_tests(kirsch_unit_tests)
