// 辞書 Map<K, V> と集合 Set<T>。どちらも値型（コピーは書き換えるまで中身を共有する）
// 順に取り出すと、キー（要素）の小さい順になる

struct Point {
    int x;
    int y;
};

int main() {
    Map<string, int> ages = ["bob": 30, "alice": 25];
    ages["carol"] = 41;       // キーがなければ加える
    ages["bob"] += 1;         // あるキーの値を書き換える
    println(ages.len);                    // expect: 3
    println(ages["bob"]);                 // expect: 31
    println(ages.get("dave") ?? -1);      // expect: -1
    println(ages.contains("alice"));      // expect: true
    for (auto (name, age) in ages) {
        println("{name} {age}");
    }
    // expect: alice 25
    // expect: bob 31
    // expect: carol 41

    // コピーは別の値
    Map<string, int> copy = ages;
    println(copy.remove("alice"));        // expect: true
    println(copy.remove("alice"));        // expect: false
    println("{ages.len} {copy.len}");     // expect: 3 2

    // 単語を数える
    Map<string, int> counts = [];
    for (string w in "b a c a b a".split(" ")) {
        counts[w] = (counts.get(w) ?? 0) + 1;
    }
    for (auto (w, n) in counts) {
        println("{w}={n}");
    }
    // expect: a=3
    // expect: b=2
    // expect: c=1
    List<string> words = counts.keys();
    List<int> numbers = counts.values();
    println("{words.len} {numbers[0]}");  // expect: 3 3

    // 値は何でもよい。値の中身も書き換えられる
    Map<int, List<int>> groups = [];
    groups[1] = [];
    groups[1].push(10);
    groups[1].push(11);
    println(groups[1].len);               // expect: 2
    Map<char, Point> points = ['a': Point{x: 1, y: 2}];
    points['a'].x = 5;
    println(points['a'].x + points['a'].y); // expect: 7

    // 型を書かなければ、最初の組から決める
    auto names = [1: "one", 2: "two"];
    println(names[2]);                    // expect: two
    names.clear();
    println(names.len);                   // expect: 0

    Set<int> seen = [3, 1, 3];
    println(seen.len);                    // expect: 2
    println(seen.insert(2));              // expect: true
    println(seen.insert(2));              // expect: false
    println(seen.contains(3));            // expect: true
    Set<int> other = seen;
    other.remove(1);
    for (auto x in seen) {
        println(x);
    }
    // expect: 1
    // expect: 2
    // expect: 3
    println(other.items().len);           // expect: 2
    return 0;
}
