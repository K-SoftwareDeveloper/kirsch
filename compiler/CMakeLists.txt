# kirsch コマンド本体（docs/tech-stack.md §1, §6）

find_package(CLI11 CONFIG REQUIRED)

# プロジェクトのバージョンをコードに渡す
configure_file(
    driver/version.hpp.in
    ${CMAKE_CURRENT_BINARY_DIR}/generated/kirsch/version.hpp
    @ONLY
)

# 生成した kirsch/version.hpp を使うためのターゲット。
# kirsch 本体と単体テスト (tests/unit/) の両方から使う。
add_library(kirsch_version INTERFACE)
add_library(kirsch::version ALIAS kirsch_version)
target_include_directories(kirsch_version INTERFACE
    ${CMAKE_CURRENT_BINARY_DIR}/generated
)

# メッセージの言語（英語・日本語）と対訳の表（i18n/i18n.hpp）。
add_library(kirsch_i18n STATIC
    i18n/i18n.cpp
)
add_library(kirsch::i18n ALIAS kirsch_i18n)
target_include_directories(kirsch_i18n PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(kirsch_i18n PRIVATE
    kirsch::warnings
)

# OS ごとに違う処理（platform/platform.hpp。docs/tech-stack.md §6）。
add_library(kirsch_platform STATIC
    platform/platform.cpp
)
add_library(kirsch::platform ALIAS kirsch_platform)
target_include_directories(kirsch_platform PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(kirsch_platform PRIVATE
    kirsch::warnings
    ${CMAKE_DL_LIBS}
)

# ソース管理: ファイルの読み込みと位置情報（行・列）。
# kirsch 本体と単体テスト (tests/unit/) の両方から使う。
add_library(kirsch_source STATIC
    source/source_manager.cpp
)
add_library(kirsch::source ALIAS kirsch_source)
target_include_directories(kirsch_source PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(kirsch_source
    PUBLIC
        kirsch::i18n
    PRIVATE
        kirsch::warnings
)

# エラーメッセージ（診断）: エラーコード、診断の組み立て、rustc 風の表示。
# kirsch 本体と単体テスト (tests/unit/) の両方から使う。
add_library(kirsch_diag STATIC
    diag/code.cpp
    diag/diagnostic.cpp
    diag/render.cpp
)
add_library(kirsch::diag ALIAS kirsch_diag)
target_include_directories(kirsch_diag PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(kirsch_diag
    PUBLIC
        kirsch::source
    PRIVATE
        kirsch::platform
        kirsch::warnings
)

# 字句解析: ソースをトークンの列に切り分ける。
# kirsch 本体と単体テスト (tests/unit/) の両方から使う。
add_library(kirsch_lexer STATIC
    lexer/lexer.cpp
    lexer/literal.cpp
    lexer/token.cpp
)
add_library(kirsch::lexer ALIAS kirsch_lexer)
target_include_directories(kirsch_lexer PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(kirsch_lexer
    PUBLIC
        kirsch::diag
        kirsch::source
    PRIVATE
        # 浮動小数リテラルの読み取り（kirsch/parse_float.hpp）
        kirsch::rt
        kirsch::warnings
)

# AST: 構文木のノードの定義、アリーナアロケータ、デバッグ用の出力。
# kirsch 本体と単体テスト (tests/unit/) の両方から使う。
add_library(kirsch_ast STATIC
    ast/arena.cpp
    ast/ast.cpp
    ast/dump.cpp
)
add_library(kirsch::ast ALIAS kirsch_ast)
target_include_directories(kirsch_ast PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(kirsch_ast
    PUBLIC
        kirsch::lexer
        kirsch::source
    PRIVATE
        kirsch::warnings
)

# 構文解析: トークンの列から AST を作る（再帰下降 + 式は Pratt パーサ）。
# kirsch 本体と単体テスト (tests/unit/) の両方から使う。
add_library(kirsch_parser STATIC
    parser/parser.cpp
)
add_library(kirsch::parser ALIAS kirsch_parser)
target_include_directories(kirsch_parser PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(kirsch_parser
    PUBLIC
        kirsch::ast
        kirsch::diag
        kirsch::lexer
        kirsch::source
    PRIVATE
        kirsch::warnings
)

# フォーマッタ（`kirsch fmt`）: トークンとコメントの並びを変えずに空白を整える。
# kirsch 本体と単体テスト (tests/unit/) の両方から使う。
add_library(kirsch_format STATIC
    format/format.cpp
)
add_library(kirsch::format ALIAS kirsch_format)
target_include_directories(kirsch_format PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(kirsch_format
    PUBLIC
        kirsch::diag
        kirsch::source
    PRIVATE
        kirsch::ast
        kirsch::lexer
        kirsch::parser
        kirsch::warnings
)

# 意味解析: 名前解決、型検査、未初期化変数の検査。
# kirsch 本体と単体テスト (tests/unit/) の両方から使う。
add_library(kirsch_sema STATIC
    sema/sema.cpp
    sema/stdlib.cpp
    sema/type.cpp
)
add_library(kirsch::sema ALIAS kirsch_sema)
target_include_directories(kirsch_sema PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(kirsch_sema
    PUBLIC
        kirsch::ast
        kirsch::diag
        kirsch::lexer
        kirsch::source
    PRIVATE
        kirsch::warnings
)

# KIR: 型付き中間表現の定義、AST → KIR の変換、デバッグ用の出力。
# kirsch 本体と単体テスト (tests/unit/) の両方から使う。
add_library(kirsch_kir STATIC
    kir/dump.cpp
    kir/flatten.cpp
    kir/kir.cpp
    kir/last_use.cpp
    kir/lower.cpp
)
add_library(kirsch::kir ALIAS kirsch_kir)
target_include_directories(kirsch_kir PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(kirsch_kir
    PUBLIC
        kirsch::ast
        kirsch::sema
        kirsch::source
    PRIVATE
        kirsch::warnings
)

# C++ 生成: KIR から C++23 のソースを作る。
# kirsch 本体と単体テスト (tests/unit/) の両方から使う。
add_library(kirsch_codegen STATIC
    codegen/cpp.cpp
)
add_library(kirsch::codegen ALIAS kirsch_codegen)
target_include_directories(kirsch_codegen PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(kirsch_codegen
    PUBLIC
        kirsch::kir
        kirsch::source
    PRIVATE
        kirsch::warnings
)

# ドライバ: .kirsch → C++ の一連の処理と、C++ コンパイラの呼び出し。
# kirsch 本体と単体テスト (tests/unit/) の両方から使う。
find_package(reproc++ CONFIG REQUIRED)
find_package(tomlplusplus CONFIG REQUIRED)
find_package(xxHash CONFIG REQUIRED)
add_library(kirsch_driver STATIC
    driver/add.cpp
    driver/bundled.cpp
    driver/compile.cpp
    driver/deps.cpp
    driver/manifest.cpp
    driver/cmake_build.cpp
    driver/project.cpp
    driver/toolchain.cpp
    driver/update.cpp
    driver/vcpkg.cpp
)
add_library(kirsch::driver ALIAS kirsch_driver)
target_include_directories(kirsch_driver PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(kirsch_driver
    PUBLIC
        # compile.hpp が ast（ProgramAnalysis）と codegen/cpp.hpp（CppFile）を含む
        kirsch::ast
        kirsch::codegen
        kirsch::diag
        kirsch::kir
        kirsch::sema
        kirsch::source
    PUBLIC
        kirsch::platform
    PRIVATE
        kirsch::lexer
        kirsch::parser
        kirsch::warnings
        kirsch::version
        reproc++
        tomlplusplus::tomlplusplus
        xxHash::xxhash
)
# 開発中（インストールしていないとき）にランタイムのヘッダを見つけるため
target_compile_definitions(kirsch_driver PRIVATE
    KIRSCH_SOURCE_RUNTIME_INCLUDE="${PROJECT_SOURCE_DIR}/runtime/include"
    KIRSCH_SOURCE_LIB_DIR="${PROJECT_SOURCE_DIR}/lib"
    KIRSCH_SOURCE_TRIPLETS_DIR="${PROJECT_SOURCE_DIR}/triplets"
    KIRSCH_SOURCE_INSTALL_SCRIPT="${PROJECT_SOURCE_DIR}/install.sh"
)

# LSP サーバー（`kirsch lsp`。docs/tech-stack.md §5.1）。
# kirsch 本体と単体テスト (tests/unit/) の両方から使う。
find_package(nlohmann_json CONFIG REQUIRED)
add_library(kirsch_lsp STATIC
    lsp/analysis.cpp
    lsp/completion.cpp
    lsp/hover.cpp
    lsp/index.cpp
    lsp/json_rpc.cpp
    lsp/position.cpp
    lsp/server.cpp
    lsp/symbols.cpp
    lsp/uri.cpp
)
add_library(kirsch::lsp ALIAS kirsch_lsp)
target_include_directories(kirsch_lsp PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(kirsch_lsp
    PUBLIC
        # analysis.hpp が driver/compile.hpp（ProgramAnalysis）を含む
        kirsch::driver
        kirsch::source
        nlohmann_json::nlohmann_json
    PRIVATE
        kirsch::ast
        kirsch::diag
        kirsch::format
        kirsch::sema
        kirsch::version
        kirsch::warnings
)
# 例外を使わない方針（docs/tech-stack.md §2.1）。型を確かめずに値を取り出すと abort する。
# 使う側（単体テスト）とそろえるため PUBLIC にする
target_compile_definitions(kirsch_lsp PUBLIC JSON_NOEXCEPTION)

# C のヘッダから extern cpp の宣言を生成する（`kirsch bindgen`）。libclang は実行時に読み込む
# ので、ビルドに要るのはヘッダ（clang-c/Index.h）だけ。なければ bindgen なしでビルドする
# （macOS は Homebrew の llvm、Windows は MSYS2 の clang か LLVM の公式のインストーラ）
find_path(KIRSCH_CLANG_C_INCLUDE clang-c/Index.h
    PATHS /usr/lib/llvm-21/include /usr/lib/llvm-20/include /usr/lib/llvm-19/include
          /usr/lib/llvm-18/include
          /opt/homebrew/opt/llvm/include /usr/local/opt/llvm/include
          "C:/Program Files/LLVM/include"
)
add_library(kirsch_bindgen STATIC
    bindgen/bindgen.cpp
    bindgen/vk_registry.cpp
    bindgen/xml.cpp
)
add_library(kirsch::bindgen ALIAS kirsch_bindgen)
target_include_directories(kirsch_bindgen PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(kirsch_bindgen
    PUBLIC
        kirsch::diag
    PRIVATE
        kirsch::platform
        kirsch::warnings
)
if(KIRSCH_CLANG_C_INCLUDE)
    target_include_directories(kirsch_bindgen SYSTEM PRIVATE ${KIRSCH_CLANG_C_INCLUDE})
    target_compile_definitions(kirsch_bindgen PRIVATE KIRSCH_HAVE_LIBCLANG=1)
else()
    message(STATUS "clang-c/Index.h が見つからないので、kirsch bindgen なしでビルドする")
    target_compile_definitions(kirsch_bindgen PRIVATE KIRSCH_HAVE_LIBCLANG=0)
endif()

add_executable(kirsch
    driver/main.cpp
)
kirsch_add_utf8_manifest(kirsch)

target_include_directories(kirsch PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(kirsch PRIVATE
    CLI11::CLI11
    kirsch::bindgen
    kirsch::diag
    kirsch::driver
    kirsch::format
    kirsch::lsp
    kirsch::platform
    kirsch::source
    kirsch::version
    kirsch::warnings
    reproc++
)

# インストール（`cmake --install`）: bin/kirsch。ランタイムは runtime/CMakeLists.txt で入れる。
install(TARGETS kirsch RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
# 同梱のライブラリ（driver/bundled.hpp）: share/kirsch/lib
install(DIRECTORY ${PROJECT_SOURCE_DIR}/lib/
    DESTINATION ${CMAKE_INSTALL_DATADIR}/kirsch/lib
)
# vcpkg の triplet（Windows で、ライブラリを Clang でビルドする）: share/kirsch/triplets
install(DIRECTORY ${PROJECT_SOURCE_DIR}/triplets/
    DESTINATION ${CMAKE_INSTALL_DATADIR}/kirsch/triplets
)
# セットアップ・更新のスクリプト（driver/update.hpp。`kirsch update` が呼ぶ）: share/kirsch/install.sh
install(PROGRAMS ${PROJECT_SOURCE_DIR}/install.sh
    DESTINATION ${CMAKE_INSTALL_DATADIR}/kirsch
)
