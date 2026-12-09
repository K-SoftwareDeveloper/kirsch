// タプル: 型 `(int, string)`・リテラル `(1, "a")`・要素 `t.0`・範囲 for の分割代入
(int, int) div_mod(int a, int b) => (a / b, a % b);

struct Named {
    (string, int) pair;
};

void main() {
    auto q = div_mod(17, 5);
    println("{q.0} {q.1}");                     // expect: 3 2

    // 型の決まった所では、要素のリテラルの型もそこから決まる
    (i64, bool) t = (5, true);
    println("{t.0} {t.1}");                     // expect: 5 true

    // 入れ子のタプル（`n.0.1` は `(n.0).1`）
    auto n = ((1, 2), "x");
    println(n.0.1);                             // expect: 2
    println(n.1);                               // expect: x

    // タプルのリスト。範囲 for で要素を分けて取り出せる
    List<(string, int)> scores = [("alice", 90), ("bob", 72)];
    scores.push(("carol", 85));
    for (auto (name, score) in scores) {
        println("{name}: {score}");
    }
    // expect: alice: 90
    // expect: bob: 72
    // expect: carol: 85

    // タプルは値型（コピーは別の値）
    auto copy = t;
    t = (6, false);
    println("{copy.0} {t.0}");                  // expect: 5 6

    Named named = Named{("k", 1)};
    println(named.pair.0);                      // expect: k
}
