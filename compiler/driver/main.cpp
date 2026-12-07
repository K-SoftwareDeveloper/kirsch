#include <kirsch/version.hpp>

#include <CLI/CLI.hpp>

#include <string>

// main の引数の型は規格で決まっているので const を付けられない
int main(int argc, char** argv) { // NOLINT(misc-const-correctness)
    CLI::App app{"kirsch: a programming language that compiles to C++23", "kirsch"};
    app.set_version_flag("-V,--version", std::string{"kirsch "} + std::string{kirsch::version});

    // CLI11 は解析エラーを例外で知らせる。kirsch のコードは例外を使わない方針
    // (docs/tech-stack.md §2.1) なので、CLI11 との境界であるここでだけ受け止める。
    CLI11_PARSE(app, argc, argv);

    return 0;
}
