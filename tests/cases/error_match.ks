// match の書き方・使い方の誤り
enum Color { Red, Green, Blue }

enum Shape {
    Circle(f64 radius),
    Rect(f64 w, f64 h),
}

enum Other { Red, Yellow }

enum Pair { Both(Color, Color) }

struct Config {
    int level = match (1) { _ => 0 }; // expect-error: E0349
}

int pick(Color c) {
    // 網羅していない
    return match (c) { // expect-error: E0348
        Red => 1,
        Green => 2,
    };
}

int both(Pair p) {
    // 入れ子のパターンでも網羅性を調べる（Pair.Both(Color.Green, Color.Green) が漏れている）
    return match (p) { // expect-error: E0348
        Both(Red, _) => 1,
        Both(_, Red) => 2,
        Both(Blue, _) => 3,
        Both(_, Blue) => 4,
    };
}

void main() {
    Color c = Color.Red;
    int n = 3;

    // 整数は `_` がなければ網羅できない
    int a = match (n) { 1 => 1, 2 => 2 }; // expect-error: E0348

    // 前の腕がすべて受け取る腕
    int b = match (c) {
        _ => 0,
        Red => 1, // expect-warning: W0001
    };
    int b2 = match (n) {
        1 => 1,
        1 => 2, // expect-warning: W0001
        _ => 3,
    };

    // パターンの型が合わない
    int d = match (n) { "one" => 1, _ => 0 }; // expect-error: E0347
    int e = match (c) { Other.Red => 1, _ => 0 }; // expect-error: E0347
    int f = match (n) { Circle(r) => 1, _ => 0 }; // expect-error: E0347
    // Purple は変数になる（何にでも当てはまる）
    int g = match (c) { Purple => 1, _ => 0 }; // expect-warning: W0001
    int h = match (c) { Color.Purple => 1, _ => 0 }; // expect-error: E0322
    int i = match (c) { Nope.Red => 1, _ => 0 };     // expect-error: E0300

    // ケースの値の数・括弧
    Shape s = Shape.Circle(1.0);
    int j = match (s) { Circle => 1, _ => 0 };          // expect-error: E0347
    int k = match (s) { Rect(w) => 1, _ => 0 };         // expect-error: E0307
    int l = match (c) { Red() => 1, _ => 0 };           // expect-error: E0347
    int m = match (n) { 1.5 => 1, _ => 0 };             // expect-error: E0347
    int o = match (n) { null => 1, _ => 0 };            // expect-error: E0347

    // 腕の値の型が合わない
    int p = match (c) { Red => 1, _ => "x" }; // expect-error: E0303
    auto q = match (c) { Red => 1, _ => true }; // expect-error: E0303

    // 値を求める match のブロックの腕は、抜けなければならない
    int r = match (c) {
        Red => {
            println(1);
        } // expect-error: E0349
        _ => 0,
    };

    // 取り出した変数は読み取り専用
    match (s) {
        Circle(radius) => {
            radius = 2.0; // expect-error: E0309
        }
        _ => {}
    }

    // 取り出した変数は、その腕の中だけで使える
    match (s) {
        Circle(x) => println(x),
        _ => println(x), // expect-error: E0300
    }

    // 同じパターンで同じ名前を 2 回取り出せない
    match (s) {
        Rect(w, w) => {} // expect-error: E0301
        _ => {}
    }

    // void の値は照合できない
    match (println(1)) { // expect-error: E0314
        _ => {}
    }

    // for の更新式には書けない
    for (int x = 0; x < 3; x += match (x) { _ => 1 }) { // expect-error: E0349
    }
}
