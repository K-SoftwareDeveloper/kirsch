// defer: スコープを抜けるときに、後に書いたものから実行する
struct Log {
    string text = "";

    void add(string s) {
        text += s;
    }
}

void basic(ref Log log) {
    log.add("1");
    defer log.add("4");
    defer log.add("3");
    log.add("2");
}

// return の値は defer より先に決まる
int returned(ref Log log) {
    int x = 10;
    defer {
        x = 99;
        log.add("[defer x={x}]");
    }
    return x;
}

// 途中の return でも実行する。defer を書く前に return したら実行しない
void early(ref Log log, bool stop_before, bool stop_after) {
    if (stop_before) {
        return;
    }
    defer log.add("D");
    if (stop_after) {
        log.add("R");
        return;
    }
    log.add("E");
}

int main() {
    Log log = Log{};
    basic(ref log);
    println(log.text);                  // expect: 1234

    log = Log{};
    println(returned(ref log));         // expect: 10
    println(log.text);                  // expect: [defer x=99]

    log = Log{};
    early(ref log, true, false);
    early(ref log, false, true);
    early(ref log, false, false);
    println(log.text);                  // expect: RDED

    // ループの中の defer は、繰り返すたびに実行する。break / continue でも実行する
    log = Log{};
    for (auto i in 0..5) {
        defer log.add("{i};");
        if (i == 1) {
            continue;
        }
        if (i == 3) {
            break;
        }
        log.add("i");
    }
    println(log.text);                  // expect: i0;1;i2;3;

    // ブロックの中の defer はブロックを抜けるときに実行する
    log = Log{};
    {
        defer log.add("inner ");
        log.add("block ");
    }
    log.add("after");
    println(log.text);                  // expect: block inner after

    // defer の本体は実行するときの値を使う
    int n = 1;
    string seen = "";
    {
        defer seen = "n={n}";
        n = 2;
    }
    println(seen);                      // expect: n=2

    // defer の中の defer とループ
    log = Log{};
    {
        defer {
            defer log.add("b");
            for (auto i in 0..3) {
                if (i == 2) {
                    break;
                }
                log.add("{i}");
            }
        }
        log.add("a");
    }
    println(log.text);                  // expect: a01b
    return 0;
}
