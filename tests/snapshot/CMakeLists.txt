# スナップショットテスト（docs/tech-stack.md §2.5）
#
# tests/cases/*.kirsch を1ファイル1テストとして CTest に登録する。
# 各テストは kirsch_snapshot_runner が `kirsch run <file>` を実行し、
# ファイル中の `// expect:` / `// expect-error:` と比べる。書き方は tests/cases/README.md。

find_package(reproc++ CONFIG REQUIRED)

# 期待値の読み取りと比較（単体テストからも使う）
add_library(kirsch_snapshot STATIC
    expectation.cpp
)
add_library(kirsch::snapshot ALIAS kirsch_snapshot)
target_include_directories(kirsch_snapshot PUBLIC
    ${PROJECT_SOURCE_DIR}/tests
)
target_link_libraries(kirsch_snapshot PRIVATE
    kirsch::warnings
)

add_executable(kirsch_snapshot_runner
    runner_main.cpp
)
target_link_libraries(kirsch_snapshot_runner PRIVATE
    kirsch::snapshot
    reproc++
    kirsch::warnings
)

# kirsch_add_snapshot_tests(<名前の接頭辞> <.kirsch のあるディレクトリ> <kirsch のターゲット>
#                           [WILL_FAIL] [ENVIRONMENT <変数=値>...])
#
# ディレクトリ内の *.kirsch を「<接頭辞>/<ファイル名>」という名前のテストとして登録する。
# WILL_FAIL を付けると、不合格（[FAIL]）になることを確かめるテストになる。
# ENVIRONMENT に書いた環境変数を設定してテストを実行する。
function(kirsch_add_snapshot_tests prefix dir compiler)
    cmake_parse_arguments(PARSE_ARGV 3 arg "WILL_FAIL" "" "ENVIRONMENT")

    # CONFIGURE_DEPENDS: .kirsch を追加・削除したら次のビルドで自動的に登録し直す
    file(GLOB cases CONFIGURE_DEPENDS ${dir}/*.kirsch)
    foreach(case IN LISTS cases)
        get_filename_component(name ${case} NAME_WE)
        set(test_name ${prefix}/${name})
        add_test(NAME ${test_name}
            COMMAND kirsch_snapshot_runner $<TARGET_FILE:${compiler}> ${case}
        )
        set_tests_properties(${test_name} PROPERTIES
            LABELS snapshot
            TIMEOUT 60
        )
        if(arg_ENVIRONMENT)
            set_tests_properties(${test_name} PROPERTIES ENVIRONMENT "${arg_ENVIRONMENT}")
        endif()
        if(arg_WILL_FAIL)
            # 終了コードではなく出力で判定する。起動失敗（[ERROR]）やクラッシュ、
            # 別の理由での不合格を「期待どおりの不合格」と取り違えないため、
            # ファイル中の `// selftest-fail-reason: <理由>` が [FAIL] の行に出ることを確かめる。
            file(STRINGS ${case} reason_line
                REGEX "^// selftest-fail-reason: " LIMIT_COUNT 1 ENCODING UTF-8)
            if(reason_line STREQUAL "" OR reason_line MATCHES "^// selftest-fail-reason: *$")
                message(FATAL_ERROR "${case}: `// selftest-fail-reason: <理由>` がない")
            endif()
            string(REGEX REPLACE "^// selftest-fail-reason: " "" reason "${reason_line}")
            # 理由を書き換えたら configure し直す
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${case})
            set_tests_properties(${test_name} PROPERTIES
                PASS_REGULAR_EXPRESSION "\\[FAIL\\][^\n]*${reason}"
            )
        endif()
    endforeach()
endfunction()

# 本物のテストケース。生成した C++ は警告をエラーにしてコンパイルする（生成コードの警告は
# kirsch のバグ。docs/tech-stack.md §2.5）。KIRSCH_CXXFLAGS は compiler/driver/toolchain.hpp。
kirsch_add_snapshot_tests(snapshot ${PROJECT_SOURCE_DIR}/tests/cases kirsch
    ENVIRONMENT
        "KIRSCH_CXXFLAGS=-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror"
)

# スレッドを使うテストケース（threads*.kirsch / parallel*.kirsch）を、生成コードを ThreadSanitizer 付きで
# コンパイルしてもう一度走らせる（KIRSCH_ENABLE_TSAN のときだけ。データ競合があれば
# ThreadSanitizer が報告し、終了コードが 0 でなくなる）
if(KIRSCH_ENABLE_TSAN)
    file(GLOB tsan_cases CONFIGURE_DEPENDS
        ${PROJECT_SOURCE_DIR}/tests/cases/threads*.kirsch
        ${PROJECT_SOURCE_DIR}/tests/cases/parallel*.kirsch)
    foreach(case IN LISTS tsan_cases)
        get_filename_component(name ${case} NAME_WE)
        add_test(NAME tsan/${name}
            COMMAND kirsch_snapshot_runner $<TARGET_FILE:kirsch> ${case}
        )
        set_tests_properties(tsan/${name} PROPERTIES
            LABELS "snapshot;tsan"
            TIMEOUT 300
            ENVIRONMENT
                "KIRSCH_CXXFLAGS=-fsanitize=thread -fno-omit-frame-pointer -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror;TSAN_OPTIONS=halt_on_error=1"
        )
    endforeach()
endif()

# 複数のモジュールに分かれたプロジェクト（tests/projects/<名前>/kirsch.toml）。
# src/main.kirsch（とほかの .kirsch）の期待値と、そのディレクトリで `kirsch run` した結果を比べる。
file(GLOB project_manifests CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/tests/projects/*/kirsch.toml)
foreach(manifest IN LISTS project_manifests)
    get_filename_component(project_dir ${manifest} DIRECTORY)
    get_filename_component(name ${project_dir} NAME)
    add_test(NAME project/${name}
        COMMAND kirsch_snapshot_runner $<TARGET_FILE:kirsch> ${project_dir}
    )
    set_tests_properties(project/${name} PROPERTIES
        LABELS snapshot
        TIMEOUT 120
        ENVIRONMENT "KIRSCH_CXXFLAGS=-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror"
    )
endforeach()

# vcpkg から取得した C/C++ ライブラリを使うプロジェクト（tests/projects-vcpkg/<名前>/）。
# kirsch のビルドに vcpkg を使ったときだけ登録し、その vcpkg を使う（VCPKG_ROOT）。
# ライブラリのソースを取得するので、ネットワークが要る（vcpkg のバイナリキャッシュにあれば要らない）。
if(CMAKE_TOOLCHAIN_FILE MATCHES "/scripts/buildsystems/vcpkg\\.cmake$")
    cmake_path(GET CMAKE_TOOLCHAIN_FILE PARENT_PATH vcpkg_scripts)
    cmake_path(GET vcpkg_scripts PARENT_PATH vcpkg_scripts)
    cmake_path(GET vcpkg_scripts PARENT_PATH vcpkg_root)
    file(GLOB vcpkg_manifests CONFIGURE_DEPENDS
        ${PROJECT_SOURCE_DIR}/tests/projects-vcpkg/*/kirsch.toml)
    foreach(manifest IN LISTS vcpkg_manifests)
        get_filename_component(project_dir ${manifest} DIRECTORY)
        get_filename_component(name ${project_dir} NAME)
        add_test(NAME project-vcpkg/${name}
            COMMAND kirsch_snapshot_runner $<TARGET_FILE:kirsch> ${project_dir}
        )
        set_tests_properties(project-vcpkg/${name} PROPERTIES
            LABELS "snapshot;vcpkg"
            TIMEOUT 900
            ENVIRONMENT
                "VCPKG_ROOT=${vcpkg_root};KIRSCH_CXXFLAGS=-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror"
        )
    endforeach()
endif()

# 同梱の gfx ライブラリ（GLFW・Vulkan。lib/gfx）を使うプロジェクト（tests/projects-gfx/<名前>/）と、
# そのサンプル（examples/gfx/<名前>/。窓を開くので、ビルドだけ確かめる）。
# vcpkg（volk）と、システムの GLFW（pkg-config の glfw3）があるときだけ登録する。実行には Vulkan の
# ドライバが要る（画面のない環境ではソフトウェアの lavapipe でよい）。
if(CMAKE_TOOLCHAIN_FILE MATCHES "/scripts/buildsystems/vcpkg\\.cmake$")
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(KIRSCH_TEST_GLFW3 QUIET glfw3)
    endif()
    if(KIRSCH_TEST_GLFW3_FOUND)
        file(GLOB gfx_manifests CONFIGURE_DEPENDS
            ${PROJECT_SOURCE_DIR}/tests/projects-gfx/*/kirsch.toml)
        foreach(manifest IN LISTS gfx_manifests)
            get_filename_component(project_dir ${manifest} DIRECTORY)
            get_filename_component(name ${project_dir} NAME)
            add_test(NAME project-gfx/${name}
                COMMAND kirsch_snapshot_runner $<TARGET_FILE:kirsch> ${project_dir}
            )
            set_tests_properties(project-gfx/${name} PROPERTIES
                LABELS "snapshot;vcpkg;gfx"
                TIMEOUT 900
                ENVIRONMENT
                    "VCPKG_ROOT=${vcpkg_root};KIRSCH_CXXFLAGS=-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror"
            )
        endforeach()
        file(GLOB example_manifests CONFIGURE_DEPENDS
            ${PROJECT_SOURCE_DIR}/examples/gfx/*/kirsch.toml)
        foreach(manifest IN LISTS example_manifests)
            get_filename_component(project_dir ${manifest} DIRECTORY)
            get_filename_component(name ${project_dir} NAME)
            add_test(NAME example-gfx/${name}
                COMMAND ${CMAKE_COMMAND}
                    -DKIRSCH=$<TARGET_FILE:kirsch>
                    -DPROJECT=${project_dir}
                    -DWORK=${CMAKE_CURRENT_BINARY_DIR}/example-gfx-${name}
                    -P ${CMAKE_CURRENT_SOURCE_DIR}/build_example.cmake
            )
            set_tests_properties(example-gfx/${name} PROPERTIES
                LABELS "vcpkg;gfx"
                TIMEOUT 900
                ENVIRONMENT
                    "VCPKG_ROOT=${vcpkg_root};KIRSCH_CXXFLAGS=-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror"
            )
        endforeach()
    endif()
endif()

# 仕組み自体のテスト（偽のコンパイラを使う）
add_executable(kirsch_fake_compiler
    selftest/fake_kirsch.cpp
)
target_link_libraries(kirsch_fake_compiler PRIVATE
    kirsch::warnings
)
kirsch_add_snapshot_tests(snapshot-selftest/pass
    ${CMAKE_CURRENT_SOURCE_DIR}/selftest/pass kirsch_fake_compiler)
kirsch_add_snapshot_tests(snapshot-selftest/fail
    ${CMAKE_CURRENT_SOURCE_DIR}/selftest/fail kirsch_fake_compiler WILL_FAIL)

# 既存のテストは日本語のメッセージを確かめているので、日本語で走らせる（英語は cli/lang で確かめる）
get_property(kirsch_tests DIRECTORY PROPERTY TESTS)
if(kirsch_tests)
    set_property(TEST ${kirsch_tests} APPEND PROPERTY ENVIRONMENT_MODIFICATION "KIRSCH_LANG=set:ja")
endif()
