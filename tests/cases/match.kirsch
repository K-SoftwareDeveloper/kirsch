// match: ケース・値の取り出し・入れ子・リテラル・`_` のパターン、式と文の match、
// 腕のブロック、式の途中の match（評価の順）
enum Color { Red, Green, Blue }

enum Shape {
    Circle(f64 radius),
    Rect(f64 w, f64 h),
    Empty,
}

enum Expr {
    Num(int),
    Add(Expr lhs, Expr rhs),
    Mul(Expr lhs, Expr rhs),
    Neg(Expr),
}

f64 area(Shape s) {
    return match (s) {
        Circle(r) => 3.0 * r * r,
        Shape.Rect(w, h) => w * h,
        Empty => 0.0,
    };
}

int eval(Expr e) {
    return match (e) {
        Num(n) => n,
        Add(l, r) => eval(l) + eval(r),
        Mul(l, r) => eval(l) * eval(r),
        Neg(inner) => -eval(inner),
    };
}

// 入れ子のパターン
string describe(Expr e) {
    return match (e) {
        Num(0) => "zero",
        Num(n) => "num {n}",
        Neg(Num(n)) => "negative literal {n}",
        Add(Num(_), Num(_)) => "sum of literals",
        _ => "complex",
    };
}

string color_name(Color c) {
    return match (c) {
        Red => "red",
        Color.Green => "green",
        Blue => "blue",
    };
}

string grade(int score) {
    return match (score) {
        100 => "perfect",
        0 => "zero",
        -1 => "invalid",
        _ => "normal",
    };
}

int take(int x) {
    println("take {x}");
    return x;
}

int first_positive(List<int> xs) {
    for (int x in xs) {
        // 腕のブロックから return する
        match (x > 0) {
            true => {
                return x;
            }
            false => {}
        }
    }
    return -1;
}

int sum_until_zero(List<int> xs) {
    int total = 0;
    for (int x in xs) {
        int v = match (x) {
            0 => {
                break;
            }
            _ => x,
        };
        total += v;
    }
    return total;
}

void main() {
    println(area(Shape.Circle(1.0)));   // expect: 3.0
    println(area(Shape.Rect(2.0, 3.0))); // expect: 6.0
    println(area(Shape.Empty));          // expect: 0.0

    Expr e = Expr.Add(Expr.Num(2), Expr.Mul(Expr.Num(3), Expr.Neg(Expr.Num(4))));
    println(eval(e)); // expect: -10

    println(describe(Expr.Num(0)));                         // expect: zero
    println(describe(Expr.Num(7)));                         // expect: num 7
    println(describe(Expr.Neg(Expr.Num(5))));               // expect: negative literal 5
    println(describe(Expr.Add(Expr.Num(1), Expr.Num(2))));  // expect: sum of literals
    println(describe(Expr.Neg(Expr.Neg(Expr.Num(1)))));     // expect: complex

    println(color_name(Color.Green)); // expect: green
    println(grade(100));              // expect: perfect
    println(grade(-1));               // expect: invalid
    println(grade(42));               // expect: normal

    // 文字列・文字・bool のリテラル
    string cmd = "stop";
    match (cmd) {
        "go" => println("going"),
        "stop" => println("stopping"), // expect: stopping
        _ => println("unknown"),
    }
    char ch = 'b';
    println(match (ch) { 'a' => 1, 'b' => 2, _ => 3 }); // expect: 2
    bool flag = false;
    println(match (flag) { true => "yes", false => "no" }); // expect: no

    // 文の match で変数に代入する（どの腕でも代入するので、後で読める）
    int code;
    match (Color.Blue) {
        Red => code = 1,
        Green => code = 2,
        Blue => {
            code = 3;
        }
    }
    println(code); // expect: 3

    // 式の途中の match: 左のオペランドを先に評価する
    int total = take(1) + match (take(2)) {
        2 => take(10),
        _ => 0,
    };
    // expect: take 1
    // expect: take 2
    // expect: take 10
    println(total); // expect: 11

    // && の右辺の match は、左辺が true のときだけ評価する
    bool b = false && match (take(5)) { _ => true };
    println(b); // expect: false

    println(first_positive([-3, 0, 4, 5])); // expect: 4
    println(sum_until_zero([1, 2, 3, 0, 100])); // expect: 6

    // match の値を T? に入れる
    int? maybe = match (Color.Red) {
        Red => null,
        _ => 1,
    };
    println(maybe ?? -1); // expect: -1
}
