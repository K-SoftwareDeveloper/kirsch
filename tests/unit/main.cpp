// 単体テストの main（Catch2）。
//
// Windows では main の argv が ANSI のコードページになり、日本語のテストの名前（CTest が
// `kirsch_unit_tests "テストの名前"` と渡す）が `?` に化ける。UTF-16 のコマンドラインから
// UTF-8 の引数を作り直して Catch2 に渡す。

#include <catch2/catch_session.hpp>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
// clang-format off
#include <windows.h>
// <windows.h> の後に含める
#include <shellapi.h>
// clang-format on

#include <string>
#include <vector>
#endif

// main の引数の型は規格で決まっているので const を付けられない。
// NOLINTNEXTLINE(misc-const-correctness,bugprone-exception-escape)
int main(int argc, char** argv) {
#if defined(_WIN32)
    int count = 0;
    wchar_t** wide = CommandLineToArgvW(GetCommandLineW(), &count);
    if (wide != nullptr) {
        std::vector<std::string> utf8;
        for (int i = 0; i < count; ++i) {
            const int size =
                WideCharToMultiByte(CP_UTF8, 0, wide[i], -1, nullptr, 0, nullptr, nullptr);
            std::string arg(static_cast<std::size_t>(size > 0 ? size - 1 : 0), '\0');
            if (size > 1) {
                WideCharToMultiByte(CP_UTF8, 0, wide[i], -1, arg.data(), size, nullptr, nullptr);
            }
            utf8.push_back(std::move(arg));
        }
        LocalFree(static_cast<HLOCAL>(wide));
        std::vector<char*> args;
        for (std::string& arg : utf8) {
            args.push_back(arg.data());
        }
        args.push_back(nullptr);
        return Catch::Session().run(count, args.data());
    }
#endif
    return Catch::Session().run(argc, argv);
}
