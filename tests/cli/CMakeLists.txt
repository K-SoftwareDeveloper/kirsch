# kirsch コマンド自体のテスト（プロジェクトの作成・ビルド・実行）。
add_test(NAME cli/project
    COMMAND ${CMAKE_COMMAND}
        -DKIRSCH=$<TARGET_FILE:kirsch>
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/project-work
        -P ${CMAKE_CURRENT_SOURCE_DIR}/project.cmake
)
set_tests_properties(cli/project PROPERTIES
    LABELS cli
    TIMEOUT 300
    # 生成した C++ の警告は kirsch のバグ（tests/snapshot/CMakeLists.txt と同じ）
    ENVIRONMENT "KIRSCH_CXXFLAGS=-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror"
)
