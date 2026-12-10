// スナップショットテストの仕組み自体を確かめるための、偽の kirsch コマンド。
//
//   fake_kirsch run <file.kirsch>
//
// 本物のコンパイラの代わりに、ファイル中の次の指示どおりに振る舞う。
//   // fake-out: <text>   標準出力に <text> と改行を書く
//   // fake-err: <text>   標準エラー出力に <text> と改行を書く
//   // fake-exit: <n>     終了コードを <n> にする（既定は 0）

#include <cstddef>
#include <cstdio>
#include <fstream>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

// `line` に `// <name>:` があれば、その後ろ（直後の空白1つは除く）を `value` に入れて
// true を返す
bool find_directive(std::string_view line, std::string_view name, std::string_view& value) {
    const std::string prefix = "// " + std::string{name} + ":";
    const std::size_t pos = line.find(prefix);
    if (pos == std::string_view::npos) {
        return false;
    }
    value = line.substr(pos + prefix.size());
    if (value.starts_with(' ')) {
        value.remove_prefix(1);
    }
    return true;
}

} // namespace

// main の引数の型は規格で決まっているので const を付けられない。
// std::format の例外は書式文字列の誤りでしか起きず、書式文字列はコンパイル時に検査される。
int main(int argc, char** argv) { // NOLINT(misc-const-correctness,bugprone-exception-escape)
    const std::span<char*> raw_args{argv, static_cast<std::size_t>(argc)};
    const std::vector<std::string> args(raw_args.begin(), raw_args.end());
    if (args.size() != 3 || args.at(1) != "run") {
        std::println(stderr, "usage: fake_kirsch run <file.kirsch>");
        return 64;
    }

    std::ifstream file{args.at(2)};
    if (!file) {
        std::println(stderr, "cannot open {}", args.at(2));
        return 66;
    }

    int exit_code = 0;
    std::string line;
    while (std::getline(file, line)) {
        std::string_view value;
        if (find_directive(line, "fake-out", value)) {
            std::println(stdout, "{}", value);
        } else if (find_directive(line, "fake-err", value)) {
            std::println(stderr, "{}", value);
        } else if (find_directive(line, "fake-exit", value)) {
            exit_code = std::stoi(std::string{value});
        }
    }
    return exit_code;
}
