// ラムダ（書き方 3 種類）・引数の型推論・関数型 `fn(int) -> int`・関数を値として使う
enum Shape {
    Circle(f64 r),
    Rect(f64 w, f64 h),
};

int apply(fn(int) -> int f, int x) => f(x);

// 引数の型・戻り値の型は、ラムダを渡した引数の関数型から決まる（U はラムダの本体から）
List<U> map<T, U>(List<T> xs, fn(T) -> U f) {
    List<U> out = [];
    for (auto x in xs) {
        out.push(f(x));
    }
    return out;
}

T fold<T, A>(List<A> xs, T init, fn(T, A) -> T f) {
    T acc = init;
    for (auto x in xs) {
        acc = f(acc, x);
    }
    return acc;
}

T twice<T>(T x, fn(T) -> T f) => f(f(x));

int square(int x) => x * x;

// ラムダを返す関数
fn(int) -> int make_adder(int n) => (int x) => x + n;

Result<int, string> parse(string s) {
    if (s == "1") {
        return Ok(1);
    }
    return Err("bad: {s}");
}

Result<int, string> sum2(fn(string) -> Result<int, string> p) {
    int a = p("1")?;
    int b = p("1")?;
    return Ok(a + b);
}

struct Counter {
    int base;
    fn(int) -> int adder() const => (x) => x + base;
};

class Button {
    string label;
    List<fn(string)> handlers = [];
    public Button(string label) { this.label = label; }
    // 引数のラムダをフィールドに入れるので escaping を付ける
    public void on_click(escaping fn(string) h) { handlers.push(h); }
    public void click() {
        for (auto h in handlers) {
            h(label);
        }
    }
    public fn() -> string describe() => () => "button {label}";
};

void main() {
    // 書き方 3 種類
    println(apply((int x) => x * 2, 5));        // expect: 10
    println(apply((x) => x + 1, 5));            // expect: 6
    auto pick = (int a, int b) {
        if (a > b) {
            return a;
        }
        return b;
    };
    println(pick(3, 9));                        // expect: 9
    fn(string) -> Result<int, string> p2 = (s) => {
        int v = parse(s)?;
        return Ok(v * 100);
    };
    println(p2("1").unwrap());                  // expect: 100

    // ジェネリックな関数に渡す
    println(map([1, 2, 3], (x) => x * 2)[2]);   // expect: 6
    println(map([1, 2, 3], (x) => "n{x}")[1]);  // expect: n2
    println(fold([1, 2, 3, 4], 0, (acc, x) => acc + x)); // expect: 10
    println(twice(3, (x) => x * x));            // expect: 81
    println(twice("ab", (s) => s + s));         // expect: abababab
    i64 big = fold([1, 2], 0, (acc, x) => acc + i64(x));
    println(big);                               // expect: 3

    // 関数を値として使う・ラムダを返す
    println(apply(square, 7));                  // expect: 49
    auto add3 = make_adder(3);
    println(add3(4));                           // expect: 7
    println(make_adder(10)(5));                 // expect: 15
    auto outer = (int x) => (int y) => x + y;
    println(outer(1)(2));                       // expect: 3
    List<fn(int) -> int> fs = [(x) => x + 1, (x) => x * 10, square];
    for (auto f in fs) {
        println(f(3));                          // expect: 4
    }                                           // expect: 30
                                                // expect: 9

    // 本体に match・`?`・defer を書ける
    auto area = (Shape s) => match (s) {
        Circle(r) => 3.0 * r * r,
        Rect(w, h) => w * h,
    };
    println(area(Shape.Rect(2.0, 3.0)));        // expect: 6.0
    println(sum2((s) => parse(s)).unwrap());    // expect: 2
    match (sum2((s) => Err("nope"))) {
        Ok(v) => println(v),
        Err(e) => println(e),                   // expect: nope
    }
    auto d = () {
        defer println("deferred");
        println("body");
    };
    d();                                        // expect: body
                                                // expect: deferred

    // 外側の変数・自身を使う
    int k = 7;
    auto h = () => k * 2;
    println(h());                               // expect: 14
    println(Counter{100}.adder()(1));           // expect: 101
    auto b = Button("ok");
    b.on_click((s) => println("clicked {s}"));
    b.on_click((s) {
        println("again {s}");
    });
    b.click();                                  // expect: clicked ok
                                                // expect: again ok
    println(b.describe()());                    // expect: button ok
}
