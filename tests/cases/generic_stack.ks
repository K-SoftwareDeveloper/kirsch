// M5 のサンプル: ジェネリックな `Stack<T>` と、リストの集計を map / filter / reduce で書く。

// ---------------------------------------------------------------------------
// ジェネリックなスタック
// ---------------------------------------------------------------------------

struct Stack<T> {
    List<T> items;

    void push(T value) {
        items.push(value);
    }

    // 一番上の値を取り除いて返す。空なら null。
    T? pop() {
        if (items.len == 0) {
            return null;
        }
        return items.pop();
    }

    // 一番上の値（取り除かない）。空なら null。
    T? peek() const {
        if (items.len == 0) {
            return null;
        }
        return items[items.len - 1];
    }

    bool is_empty() const => items.len == 0;

    int size() const => items.len;
}

Stack<T> stack_of<T>() => Stack<T>{[]};

// 括弧の対応を Stack<char> で調べる。
bool balanced(string text) {
    Stack<char> open = stack_of<char>();
    for (auto c in text.chars()) {
        if (c == '(' || c == '[' || c == '{') {
            open.push(c);
        } else if (c == ')' || c == ']' || c == '}') {
            char expected = match (c) {
                ')' => '(',
                ']' => '[',
                _ => '{',
            };
            if (char top = open.pop()) {
                if (top != expected) {
                    return false;
                }
            } else {
                return false;
            }
        }
    }
    return open.is_empty();
}

// 逆ポーランド記法の式を Stack<int> で計算する。式が正しくなければ null。
int? eval_rpn(string expr) {
    Stack<int> values = stack_of<int>();
    for (auto token in expr.split(" ")) {
        if (token == "+" || token == "-" || token == "*") {
            int? b = values.pop();
            int? a = values.pop();
            if (a == null || b == null) {
                return null;
            }
            int x = a ?? 0;
            int y = b ?? 0;
            int r = 0;
            if (token == "+") {
                r = x + y;
            } else if (token == "-") {
                r = x - y;
            } else {
                r = x * y;
            }
            values.push(r);
        } else {
            values.push(parse_digits(token));
        }
    }
    if (values.size() != 1) {
        return null;
    }
    return values.pop();
}

int parse_digits(string s) => s.chars().reduce(0, (acc, c) => acc * 10 + (int(u32(c)) - 48));

// ---------------------------------------------------------------------------
// リストの集計
// ---------------------------------------------------------------------------

struct Sale {
    string item;
    int quantity;
    int price;
}

int amount(Sale s) => s.quantity * s.price;

void report(List<Sale> sales) {
    List<int> amounts = sales.map(amount);
    int total = amounts.reduce(0, (acc, x) => acc + x);
    println("合計: {total}");

    // 1 件 1000 以上の売り上げ
    auto large = sales.filter((s) => amount(s) >= 1000);
    println("1000 以上: {large.len} 件");

    // 一番大きい売り上げ
    int best = amounts.reduce(0, (acc, x) {
        if (x > acc) {
            return x;
        }
        return acc;
    });
    if (Sale top = sales.find((s) => amount(s) == best)) {
        println("最大: {top.item} ({best})");
    }

    // 品目ごとの数量（reduce で Map にまとめる。初期値 `[]` の型は変数の型から決まる）
    Map<string, int> by_item = sales.reduce([], (m, s) {
        Map<string, int> next = m; // 引数は読み取り専用なのでコピーして書き換える
        next[s.item] = (m.get(s.item) ?? 0) + s.quantity;
        return next;
    });
    for (auto (item, quantity) in by_item) {
        println("  {item}: {quantity} 個");
    }

    // 売り上げの多い順の順位
    auto ranked = sales.sort((a, b) => amount(a) > amount(b));
    for (auto (i, s) in ranked.enumerate()) {
        if (i < 3) {
            println("{i + 1} 位: {s.item} x{s.quantity}");
        }
    }

    println("すべて 1 個以上: {sales.all((s) => s.quantity > 0)}");
    println("100 円未満がある: {sales.any((s) => s.price < 100)}");
}

void main() {
    // Stack<T>
    Stack<string> words = stack_of<string>();
    for (auto w in "a b c".split(" ")) {
        words.push(w);
    }
    println(words.size());                      // expect: 3
    if (string top = words.peek()) {
        println(top);                           // expect: c
    }
    string reversed = "";
    while (!words.is_empty()) {
        if (string w = words.pop()) {
            reversed = "{reversed}{w}";
        }
    }
    println(reversed);                          // expect: cba
    println(words.is_empty());                  // expect: true

    println(balanced("(a[b](c))"));             // expect: true
    println(balanced("(a[b)]"));                // expect: false
    println(balanced("(("));                    // expect: false

    println(eval_rpn("3 4 + 2 *") ?? -1);       // expect: 14
    println(eval_rpn("10 2 3 * -") ?? -1);      // expect: 4
    println(eval_rpn("1 +") ?? -1);             // expect: -1

    // 集計
    List<Sale> sales = [
        Sale{"pen", 10, 120},
        Sale{"notebook", 3, 450},
        Sale{"eraser", 20, 80},
        Sale{"pen", 5, 120},
        Sale{"bag", 1, 3200},
    ];
    report(sales);
    // expect: 合計: 7950
    // expect: 1000 以上: 4 件
    // expect: 最大: bag (3200)
    // expect:   bag: 1 個
    // expect:   eraser: 20 個
    // expect:   notebook: 3 個
    // expect:   pen: 15 個
    // expect: 1 位: bag x1
    // expect: 2 位: eraser x20
    // expect: 3 位: notebook x3
    // expect: すべて 1 個以上: true
    // expect: 100 円未満がある: true
}
