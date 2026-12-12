// 自動キャプチャ: 値型はコピー（読み取り専用）、参照型（class）は共有
struct Point {
    int x;
    int y;
    int sum() const => x + y;
    // struct の this はコピーしてキャプチャする
    fn() -> int snapshot() => () => x * 10 + sum();
};

class Counter {
    int n = 0;
    public void inc() { n += 1; }
    // class の this は共有する（ラムダの中で書き換えられる）
    public fn() incrementer() => () {
        n += 1;
        inc();
    };
    public int get() const => n;
};

// ラムダが生きている間、キャプチャしたオブジェクトは壊れない
fn() -> int make_counter() {
    auto c = Counter();
    auto inc = c.incrementer();
    return () {
        inc();
        return c.get();
    };
}

void main() {
    // キャプチャした時点の値をコピーする
    int total = 10;
    List<int> xs = [1, 2, 3];
    string s = "abc";
    auto f = () => total + xs.len + s.len;
    println(f());                       // expect: 16
    total = 100;
    xs.push(4);
    println(f());                       // expect: 16
    println(total);                     // expect: 100

    // class のオブジェクトは同じものを指す
    auto c = Counter();
    auto g = () {
        c.inc();
        c.inc();
    };
    g();
    println(c.get());                   // expect: 2
    auto inc = c.incrementer();
    inc();
    println(c.get());                   // expect: 4

    // struct の this
    auto p = Point{1, 2};
    auto snap = p.snapshot();
    p.x = 5;
    println(snap());                    // expect: 13
    println(p.snapshot()());            // expect: 57

    auto next = make_counter();
    println(next());                    // expect: 2
    println(next());                    // expect: 4

    // ラムダの中のローカル変数は書き換えられる
    auto sum_to = (int n) {
        int acc = 0;
        for (int i = 1; i <= n; i++) {
            acc += i;
        }
        return acc;
    };
    println(sum_to(10));                // expect: 55
}
