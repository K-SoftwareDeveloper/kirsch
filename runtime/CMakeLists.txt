# ランタイムライブラリ kirsch-rt（docs/tech-stack.md §1, §3）
#
# ヘッダだけのライブラリなので INTERFACE ライブラリとして登録する。
# 使う側は kirsch::rt をリンクすれば、インクルードパスと C++23 の指定が付く。

# ヘッダを追加したらここに書き足す
set(KIRSCH_RT_HEADERS
    kirsch/box.hpp
    kirsch/convert.hpp
    kirsch/defer.hpp
    kirsch/format.hpp
    kirsch/generic.hpp
    kirsch/int.hpp
    kirsch/io.hpp
    kirsch/lang.hpp
    kirsch/list.hpp
    kirsch/map.hpp
    kirsch/panic.hpp
    kirsch/parse_float.hpp
    kirsch/rc.hpp
    kirsch/result.hpp
    kirsch/runtime.hpp
    kirsch/stdlib.hpp
    kirsch/string.hpp
    kirsch/unique.hpp
)

add_library(kirsch_rt INTERFACE)
add_library(kirsch::rt ALIAS kirsch_rt)

list(TRANSFORM KIRSCH_RT_HEADERS PREPEND include/ OUTPUT_VARIABLE _kirsch_rt_header_paths)
target_sources(kirsch_rt INTERFACE
    FILE_SET HEADERS
    BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/include
    FILES ${_kirsch_rt_header_paths}
)

target_compile_features(kirsch_rt INTERFACE cxx_std_23)

# ---------------------------------------------------------------------------
# ヘッダ単体のコンパイル確認
# ---------------------------------------------------------------------------
# 各ヘッダを1つずつインクルードするだけの .cpp を生成してコンパイルし、
# 必要なインクルードが揃っているか・kirsch の警告設定で警告が出ないかを
# 通常のビルドのたびに確かめる。
# (CMake の VERIFY_INTERFACE_HEADER_SETS は既定のビルドに含まれず、
#  警告オプションも付けられないので使わない)
set(_kirsch_rt_check_sources)
foreach(header IN LISTS KIRSCH_RT_HEADERS)
    set(source ${CMAKE_CURRENT_BINARY_DIR}/header_check/${header}.cpp)
    file(CONFIGURE OUTPUT ${source} CONTENT "#include <${header}>\n" @ONLY)
    list(APPEND _kirsch_rt_check_sources ${source})
endforeach()

add_library(kirsch_rt_header_check OBJECT ${_kirsch_rt_check_sources})
target_link_libraries(kirsch_rt_header_check PRIVATE
    kirsch::rt
    kirsch::warnings
)
# 生成コードは例外なしでコンパイルする（docs/spec.md §2）ので、ランタイムも例外なしで
# コンパイルできることを確かめる
target_compile_options(kirsch_rt_header_check PRIVATE -fno-exceptions)

# ---------------------------------------------------------------------------
# インストール
# ---------------------------------------------------------------------------
# kirsch は、実行ファイルのあるディレクトリの ../share/kirsch/runtime/include からランタイムを
# 探す（compiler/driver/toolchain.cpp の find_runtime_include）。
install(DIRECTORY include/
    DESTINATION ${CMAKE_INSTALL_DATADIR}/kirsch/runtime/include
    FILES_MATCHING PATTERN "*.hpp"
)
