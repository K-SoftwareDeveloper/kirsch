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

# kirsch test（std.test）
add_test(NAME cli/test
    COMMAND ${CMAKE_COMMAND}
        -DKIRSCH=$<TARGET_FILE:kirsch>
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/test-work
        -P ${CMAKE_CURRENT_SOURCE_DIR}/test.cmake
)
set_tests_properties(cli/test PROPERTIES
    LABELS cli
    TIMEOUT 300
    ENVIRONMENT "KIRSCH_CXXFLAGS=-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror"
)

# kirsch fmt
add_test(NAME cli/fmt
    COMMAND ${CMAKE_COMMAND}
        -DKIRSCH=$<TARGET_FILE:kirsch>
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/fmt-work
        -P ${CMAKE_CURRENT_SOURCE_DIR}/fmt.cmake
)
set_tests_properties(cli/fmt PROPERTIES
    LABELS cli
    TIMEOUT 60
)

# git から取得する依存（git がなければ登録しない）
find_program(KIRSCH_TEST_GIT git)
if(KIRSCH_TEST_GIT)
    add_test(NAME cli/deps
        COMMAND ${CMAKE_COMMAND}
            -DKIRSCH=$<TARGET_FILE:kirsch>
            -DGIT=${KIRSCH_TEST_GIT}
            -DWORK=${CMAKE_CURRENT_BINARY_DIR}/deps-work
            -P ${CMAKE_CURRENT_SOURCE_DIR}/deps.cmake
    )
    set_tests_properties(cli/deps PROPERTIES
        LABELS cli
        TIMEOUT 300
        ENVIRONMENT "KIRSCH_CXXFLAGS=-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror"
    )
endif()
