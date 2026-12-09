// 式の途中に書いた match: 評価の順、条件付きで評価する所（&& / || / ?? / ?.）、
// 代入先・ref 引数・ループの条件
enum Op { Inc, Dec, Stop }

class Counter {
    public int value = 0;

    public int add(int n) {
        value += n;
        return value;
    }
}

int trace(string label, int x) {
    println("{label} {x}");
    return x;
}

bool trace_bool(string label, bool b) {
    println("{label} {b}");
    return b;
}

void bump(ref int x, int by) {
    x += by;
}

int sum3(int a, int b, int c) {
    return a + b + c;
}

void main() {
    // 引数は左から順に評価する（match の前の引数を先に評価する）
    int s = sum3(trace("a", 1), match (trace("b", 2)) { 2 => trace("c", 20), _ => 0 },
                 trace("d", 3));
    // expect: a 1
    // expect: b 2
    // expect: c 20
    // expect: d 3
    println(s); // expect: 24

    // 前のオペランドは、match の腕で書き換える前の値で読む
    int x = 1;
    int y = x + match (x) { _ => (x = 100) };
    println("{x} {y}"); // expect: 100 101

    // ref 引数は変数そのものを渡す（match の腕で書き換えた後の変数を書き換える）
    int r = 0;
    bump(ref r, match (r) { _ => (r = 10) });
    println(r); // expect: 20

    // メソッドを呼ぶ値は、引数の match より先に決まる
    Counter c = Counter();
    println(c.add(match (c.value) { 0 => 5, _ => 0 })); // expect: 5

    // || の右辺の match は、左辺が false のときだけ評価する
    bool t = trace_bool("left", true) || match (trace("never", 0)) { _ => false };
    // expect: left true
    println(t); // expect: true

    // ?? の右辺の match は、左辺が null のときだけ評価する
    int? none = null;
    int? some = 7;
    println(none ?? match (trace("fallback", 1)) { _ => 42 });
    // expect: fallback 1
    // expect: 42
    println(some ?? match (trace("never", 2)) { _ => 0 }); // expect: 7

    // ?. の右側の match は、値があるときだけ評価する
    Counter? maybe = null;
    int? added = maybe?.add(match (trace("never", 3)) { _ => 1 });
    println(added ?? -1); // expect: -1
    maybe = Counter();
    added = maybe?.add(match (trace("arg", 4)) { 4 => 40, _ => 0 });
    // expect: arg 4
    println(added ?? -1); // expect: 40

    // 添字と代入先（代入は右辺を先に評価するので、代入先の添字は書き換えた後の値）
    List<int> xs = [0, 0, 0];
    int i = 0;
    xs[i] = match (i) { _ => (i = 2) };
    println("{xs[0]} {xs[2]} {i}"); // expect: 0 2 2
    xs[match (i) { 2 => 1, _ => 0 }] = 9;
    println(xs[1]); // expect: 9

    // 辞書への代入
    Map<string, int> m = [];
    m["k"] = match (xs[1]) { 9 => 1, _ => 0 };
    println(m.get("k") ?? 0); // expect: 1

    // ループの条件の match は、毎回評価する
    List<Op> ops = [Op.Inc, Op.Inc, Op.Dec, Op.Inc, Op.Stop, Op.Inc];
    int pos = 0;
    int value = 0;
    while (match (ops[pos]) { Stop => false, _ => true }) {
        value += match (ops[pos]) { Inc => 1, Dec => -1, Stop => 0 };
        pos += 1;
    }
    println("{pos} {value}"); // expect: 4 2

    // for の条件の match と continue（更新式を実行してから条件を調べる）
    int count = 0;
    for (int k = 0; match (k) { 5 => false, _ => true }; k += 1) {
        if (k % 2 == 0) {
            continue;
        }
        count += 1;
    }
    println(count); // expect: 2

    // リスト・struct のリテラルの要素
    List<string> names = [match (Op.Inc) { Inc => "inc", _ => "?" }, match (Op.Dec) {
        Dec => "dec",
        _ => "?",
    }];
    println("{names[0]} {names[1]}"); // expect: inc dec

    // match の中の match
    int nested = match (Op.Dec) {
        Inc => 1,
        Dec => match (x) {
            100 => 2,
            _ => 3,
        },
        Stop => 4,
    };
    println(nested); // expect: 2
}
