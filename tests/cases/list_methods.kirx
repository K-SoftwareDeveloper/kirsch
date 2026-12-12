// リストのメソッド: map / filter / reduce / sort / find / any / all / zip / enumerate / for_each
struct Item {
    string name;
    int price;
};

bool is_even(int x) => x % 2 == 0;

// ジェネリックな関数の中でも使える（sort() には Comparable が要る）
List<T> smallest<T: Comparable>(List<T> xs, int n) {
    List<T> out = [];
    for (auto (i, x) in xs.sort().enumerate()) {
        if (i < n) {
            out.push(x);
        }
    }
    return out;
}

void main() {
    List<int> xs = [5, 3, 8, 1, 4];

    // map の結果の要素の型は、渡した関数の戻り値の型
    auto doubled = xs.map((x) => x * 2);
    println(doubled[0] + doubled[4]);           // expect: 18
    List<string> labels = xs.map((x) => "#{x}");
    println(labels[2]);                         // expect: #8

    // 関数を値として渡せる
    println(xs.filter(is_even).len);            // expect: 2

    // reduce の結果の型は初期値の型
    println(xs.reduce(0, (acc, x) => acc + x)); // expect: 21
    i64 big = xs.reduce(0, (i64 acc, x) => acc + i64(x));
    println(big);                               // expect: 21
    println(xs.reduce("", (acc, x) => "{acc}{x}")); // expect: 53814

    // sort は新しいリストを返す（元のリストは変わらない）
    auto sorted = xs.sort();
    println("{sorted[0]} {sorted[4]} {xs[0]}"); // expect: 1 8 5
    auto desc = xs.sort((a, b) => a > b);
    println(desc[0]);                           // expect: 8

    // 比べ方を渡せば、struct も並べ替えられる（安定）
    List<Item> items = [Item{"pen", 120}, Item{"cup", 80}, Item{"ink", 120}];
    for (auto item in items.sort((a, b) => a.price < b.price)) {
        println(item.name);
    }
    // expect: cup
    // expect: pen
    // expect: ink

    if (int found = xs.find((x) => x > 4)) {
        println(found);                         // expect: 5
    }
    println(xs.find((x) => x > 100) == null);   // expect: true
    println(xs.any((x) => x == 8));             // expect: true
    println(xs.all((x) => x > 1));              // expect: false

    // zip は短い方に合わせる
    for (auto (x, name) in xs.zip(["a", "b"])) {
        println("{x}={name}");
    }
    // expect: 5=a
    // expect: 3=b
    for (auto (i, x) in xs.enumerate()) {
        if (i >= 3) {
            println("{i}:{x}");
        }
    }
    // expect: 3:1
    // expect: 4:4

    // 渡した関数は関数の外に持ち出されないので、`[ref x]` でキャプチャしたラムダも渡せる
    int seen = 0;
    auto big_ones = xs.filter([ref seen](x) {
        seen += 1;
        return x > 3;
    });
    println("{seen} {big_ones.len}");           // expect: 5 3

    int sum = 0;
    xs.for_each([ref sum](x) { sum += x; });
    println(sum);                               // expect: 21

    // つなげて書ける
    int total = xs.filter((x) => x > 2).map((x) => x * 10).reduce(0, (a, b) => a + b);
    println(total);                             // expect: 200

    auto two = smallest(["pear", "fig", "apple"], 2);
    println("{two[0]} {two[1]}");               // expect: apple fig

    List<int>? maybe = [1, 2];
    if (List<int> got = maybe?.map((x) => x + 1)) {
        println(got[1]);                        // expect: 3
    }

    xs.sort(); // expect-warning: W0003
}
