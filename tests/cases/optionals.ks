// 値型の `T?`: null、暗黙の変換、`??`、`== null`、`if (T x = opt)`
struct Point {
    int x = 0;
    int y = 0;
}

struct Inventory {
    string? owner = null;
    int? capacity = null;
}

int? find(List<int> xs, int target) {
    for (int i in 0..xs.len) {
        if (xs[i] == target) {
            return i;                   // int から int? に変換する
        }
    }
    return null;
}

Point? first_point(List<Point> ps) {
    if (ps.len == 0) {
        return null;
    }
    return ps[0];
}

string describe(int? value) {
    if (int v = value) {
        return "値は {v}";
    } else {
        return "値がない";
    }
}

string describe(string? text) => text ?? "(なし)";

int fallback(ref int calls) {
    calls += 1;
    return -1;
}

int main() {
    List<int> xs = [10, 20, 30];
    println(find(xs, 20) ?? -1);        // expect: 1
    println(find(xs, 99) ?? -1);        // expect: -1

    int? a = null;
    int? b = 5;
    println(a == null);                 // expect: true
    println(b != null);                 // expect: true
    println(null == b);                 // expect: false
    println(b == 5);                    // expect: true
    println(a == b);                    // expect: false

    // 右辺は左辺に値がないときだけ評価する
    int calls = 0;
    println(b ?? fallback(ref calls));           // expect: 5
    println(calls);                     // expect: 0
    println(a ?? fallback(ref calls));           // expect: -1
    println(calls);                     // expect: 1

    // 右結合で、右辺が T? なら結果も T?
    int? c = null;
    int? d = a ?? c;
    println(d == null);                 // expect: true
    println(a ?? c ?? 7);               // expect: 7

    // 代入とオーバーロード（int は int? の describe を選ぶ）
    a = 42;
    println(describe(a));               // expect: 値は 42
    println(describe(7));               // expect: 値は 7
    int? none = null;
    println(describe(none));            // expect: 値がない
    string? name = "kirsch";
    println(describe(name));            // expect: kirsch
    name = null;
    println(describe(name));            // expect: (なし)

    // if で取り出した値は then の中だけで使える。取り出した変数は書き換えられる
    if (auto v = b) {
        v += 1;
        println(v);                     // expect: 6
    }
    println(b ?? 0);                    // expect: 5

    // struct とリスト
    List<Point> ps = [Point{1, 2}];
    if (Point p = first_point(ps)) {
        println(p.x + p.y);             // expect: 3
    }
    List<Point> empty = [];
    println(first_point(empty) == null);    // expect: true

    List<int?> slots = [1, null, 3];
    int total = 0;
    for (auto slot in slots) {
        total += slot ?? 100;
    }
    println(total);                     // expect: 104

    Inventory inv = Inventory{};
    println(inv.owner ?? "誰でもない");    // expect: 誰でもない
    println(inv.capacity == null);      // expect: true
    inv.capacity = 8;
    println(inv.capacity ?? 0);         // expect: 8

    // 浮動小数・文字・bool
    f64? ratio = 0.5;
    println(ratio ?? 1.0);              // expect: 0.5
    char? initial = 'k';
    println(initial == 'k');            // expect: true
    bool? flag = null;
    println(flag ?? false);             // expect: false
    return 0;
}
