// `[ref x]` キャプチャと、escaping でない関数型の引数
void for_each(List<int> xs, fn(int) f) {
    for (auto x in xs) {
        f(x);
    }
}

// escaping でない引数は、呼ぶ・ほかの escaping でない引数に渡す・ラムダでキャプチャできる
void each_twice(List<int> xs, fn(int) f) {
    for_each(xs, f);
    for_each(xs, (x) => f(x));
}

class Button {
    List<fn(string)> handlers = [];
    // フィールドに入れる（関数の外に持ち出す）引数には escaping を付ける
    public void on_click(escaping fn(string) h) { handlers.push(h); }
    public void click() {
        for (auto h in handlers) {
            h("btn");
        }
    }
};

class Stats {
    public int clicks = 0;
};

void main() {
    // 外側の total が書き換わる
    int total = 0;
    for_each([1, 2, 3], [ref total](int x) { total += x; });
    println(total);                             // expect: 6

    int count = 0;
    each_twice([1, 2], [ref total, ref count](x) {
        total += x;
        count++;
    });
    println(total);                             // expect: 12
    println(count);                             // expect: 4

    // その場で呼ぶ
    [ref total]() { total = 1000; }();
    println(total);                             // expect: 1000

    // 入れ子のラムダでも ref で共有する
    int sum = 0;
    for_each([1, 2], [ref sum](x) {
        for_each([10, 20], [ref sum](y) { sum += x * y; });
    });
    println(sum);                               // expect: 90

    // 長生きするラムダで状態を共有するなら class に入れる
    auto stats = Stats();
    auto b = Button();
    b.on_click((s) => println("clicked {s}"));
    b.on_click((s) { stats.clicks += 1; });
    b.click();                                  // expect: clicked btn
    b.click();                                  // expect: clicked btn
    println(stats.clicks);                      // expect: 2
}
