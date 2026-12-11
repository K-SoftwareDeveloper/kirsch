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

# C++ との連携（extern cpp・import cpp・C++ の例外）
add_test(NAME cli/cpp
    COMMAND ${CMAKE_COMMAND}
        -DKIRSCH=$<TARGET_FILE:kirsch>
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/cpp-work
        -P ${CMAKE_CURRENT_SOURCE_DIR}/cpp.cmake
)
set_tests_properties(cli/cpp PROPERTIES
    LABELS cli
    TIMEOUT 300
    ENVIRONMENT "KIRSCH_CXXFLAGS=-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror"
)

# vcpkg から取得した C/C++ ライブラリ（kirsch のビルドに vcpkg を使ったときだけ登録する。その
# vcpkg を使う）
if(CMAKE_TOOLCHAIN_FILE MATCHES "/scripts/buildsystems/vcpkg\\.cmake$")
    cmake_path(GET CMAKE_TOOLCHAIN_FILE PARENT_PATH kirsch_vcpkg_scripts)
    cmake_path(GET kirsch_vcpkg_scripts PARENT_PATH kirsch_vcpkg_scripts)
    cmake_path(GET kirsch_vcpkg_scripts PARENT_PATH kirsch_test_vcpkg_root)
    add_test(NAME cli/vcpkg
        COMMAND ${CMAKE_COMMAND}
            -DKIRSCH=$<TARGET_FILE:kirsch>
            -DWORK=${CMAKE_CURRENT_BINARY_DIR}/vcpkg-work
            -P ${CMAKE_CURRENT_SOURCE_DIR}/vcpkg.cmake
    )
    set_tests_properties(cli/vcpkg PROPERTIES
        LABELS "cli;vcpkg"
        TIMEOUT 900
        ENVIRONMENT
            "VCPKG_ROOT=${kirsch_test_vcpkg_root};KIRSCH_CXXFLAGS=-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror"
    )
endif()

# kirsch bindgen（libclang のヘッダがあって、bindgen 付きでビルドしたときだけ）
if(KIRSCH_CLANG_C_INCLUDE)
    add_test(NAME cli/bindgen
        COMMAND ${CMAKE_COMMAND}
            -DKIRSCH=$<TARGET_FILE:kirsch>
            -DWORK=${CMAKE_CURRENT_BINARY_DIR}/bindgen-work
            -P ${CMAKE_CURRENT_SOURCE_DIR}/bindgen.cmake
    )
    set_tests_properties(cli/bindgen PROPERTIES
        LABELS cli
        TIMEOUT 300
        ENVIRONMENT "KIRSCH_CXXFLAGS=-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror"
    )
endif()

# 同梱のライブラリと、システムのライブラリ（pkg-config）
add_test(NAME cli/bundled
    COMMAND ${CMAKE_COMMAND}
        -DKIRSCH=$<TARGET_FILE:kirsch>
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/bundled-work
        -P ${CMAKE_CURRENT_SOURCE_DIR}/bundled.cmake
)
set_tests_properties(cli/bundled PROPERTIES
    LABELS cli
    TIMEOUT 300
    ENVIRONMENT "KIRSCH_CXXFLAGS=-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror"
)

# kirsch update（--check だけ。git が要る）
find_program(KIRSCH_TEST_GIT git)
if(KIRSCH_TEST_GIT)
    add_test(NAME cli/update
        COMMAND ${CMAKE_COMMAND}
            -DKIRSCH=$<TARGET_FILE:kirsch>
            -DWORK=${CMAKE_CURRENT_BINARY_DIR}/update-work
            -DGIT=${KIRSCH_TEST_GIT}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/update.cmake
    )
    set_tests_properties(cli/update PROPERTIES
        LABELS cli
        TIMEOUT 120
    )
endif()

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

# メッセージの言語（kirsch.toml の lang と KIRSCH_LANG）
add_test(NAME cli/lang
    COMMAND ${CMAKE_COMMAND}
        -DKIRSCH=$<TARGET_FILE:kirsch>
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/lang-work
        -P ${CMAKE_CURRENT_SOURCE_DIR}/lang.cmake
)
set_tests_properties(cli/lang PROPERTIES
    LABELS cli
    TIMEOUT 60
)

# 英語の対訳がそろっているか（tools/i18n.py check）
find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME cli/i18n-catalog
        COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tools/i18n.py check
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
    )
    set_tests_properties(cli/i18n-catalog PROPERTIES LABELS cli)
endif()

# kirsch lsp
add_test(NAME cli/lsp
    COMMAND ${CMAKE_COMMAND}
        -DKIRSCH=$<TARGET_FILE:kirsch>
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/lsp-work
        -P ${CMAKE_CURRENT_SOURCE_DIR}/lsp.cmake
)
set_tests_properties(cli/lsp PROPERTIES
    LABELS cli
    TIMEOUT 60
)

# デバッガで .kirsch の行が見えること（gdb / lldb があるときだけ）
find_program(KIRSCH_TEST_GDB gdb)
find_program(KIRSCH_TEST_LLDB lldb)
foreach(debugger IN ITEMS gdb lldb)
    string(TOUPPER "${debugger}" upper)
    if(KIRSCH_TEST_${upper})
        add_test(NAME cli/debugger-${debugger}
            COMMAND ${CMAKE_COMMAND}
                -DKIRSCH=$<TARGET_FILE:kirsch>
                -DDEBUGGER=${KIRSCH_TEST_${upper}}
                -DWORK=${CMAKE_CURRENT_BINARY_DIR}/debugger-${debugger}-work
                -P ${CMAKE_CURRENT_SOURCE_DIR}/debugger.cmake
        )
        set_tests_properties(cli/debugger-${debugger} PROPERTIES
            LABELS "cli;debugger"
            TIMEOUT 120
        )
    endif()
endforeach()

# cmake --install で入れた kirsch
add_test(NAME cli/install
    COMMAND ${CMAKE_COMMAND}
        -DBUILD_DIR=${PROJECT_BINARY_DIR}
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/install-work
        -P ${CMAKE_CURRENT_SOURCE_DIR}/install.cmake
)
set_tests_properties(cli/install PROPERTIES
    LABELS cli
    TIMEOUT 120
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

# 既存のテストは日本語のメッセージを確かめているので、日本語で走らせる（英語は cli/lang で確かめる）
get_property(kirsch_tests DIRECTORY PROPERTY TESTS)
if(kirsch_tests)
    set_property(TEST ${kirsch_tests} APPEND PROPERTY ENVIRONMENT_MODIFICATION "KIRSCH_LANG=set:ja")
endif()

# ASCII でない文字を含むパス（Windows の ANSI のコードページで壊れないこと）
add_test(NAME cli/unicode-path
    COMMAND ${CMAKE_COMMAND}
        -DKIRSCH=$<TARGET_FILE:kirsch>
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/unicode-path-work
        -P ${CMAKE_CURRENT_SOURCE_DIR}/unicode_path.cmake
)
set(kirsch_unicode_env
    "KIRSCH_CXXFLAGS=-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror")
set(kirsch_unicode_labels cli)
# vcpkg があれば、vcpkg のライブラリを使うプロジェクトも確かめる
if(CMAKE_TOOLCHAIN_FILE MATCHES "/scripts/buildsystems/vcpkg\\.cmake$")
    list(APPEND kirsch_unicode_env "VCPKG_ROOT=${kirsch_test_vcpkg_root}")
    list(APPEND kirsch_unicode_labels vcpkg)
endif()
set_tests_properties(cli/unicode-path PROPERTIES
    LABELS "${kirsch_unicode_labels}"
    TIMEOUT 900
    ENVIRONMENT "${kirsch_unicode_env}"
)
