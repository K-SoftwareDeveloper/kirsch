# kirsch コマンド本体（docs/tech-stack.md §1, §6）

find_package(CLI11 CONFIG REQUIRED)

# プロジェクトのバージョンをコードに渡す
configure_file(
    driver/version.hpp.in
    ${CMAKE_CURRENT_BINARY_DIR}/generated/kirsch/version.hpp
    @ONLY
)

add_executable(kirsch
    driver/main.cpp
)

target_include_directories(kirsch PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR}/generated
)

target_link_libraries(kirsch PRIVATE
    CLI11::CLI11
    kirsch::warnings
)
