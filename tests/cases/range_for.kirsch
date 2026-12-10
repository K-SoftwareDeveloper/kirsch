// 範囲 for: `for (T x in a..b)` と `for (T x in list)`、`auto` による型推論
struct Point {
    int x = 0;
    int y = 0;
}

List<int> squares(int n) {
    List<int> result = [];
    for (auto i in 0..n) {
        result.push(i * i);
    }
    return result;
}

int main() {
    // 範囲は終わりを含まない
    int total = 0;
    for (int i in 1..5) {
        total += i;
    }
    println(total);                     // expect: 10

    // 空の範囲・逆向きの範囲は一度も回らない
    for (int i in 3..3) {
        println(i);
    }
    for (int i in 5..1) {
        println(i);
    }

    // 端は一度だけ評価する
    auto n = 3;
    string out = "";
    for (auto i in 0..n) {
        n = 0;
        out += "{i}";
    }
    println(out);                       // expect: 012

    // i64 の範囲
    i64 big = 0;
    for (i64 i in 4000000000..4000000003) {
        big += i;
    }
    println(big);                       // expect: 12000000003

    // リスト
    out = "";
    for (auto s in "a,b,c".split(",")) {
        out += s;
    }
    println(out);                       // expect: abc

    List<int> sq = squares(5);
    out = "";
    for (int v in sq) {
        out += "{v};";
    }
    println(out);                       // expect: 0;1;4;9;16;

    // 本体でリストを書き換えても、取り出す要素は最初の時点のもの
    List<int> xs = [1, 2, 3];
    for (auto v in xs) {
        xs.push(v * 10);
    }
    println(xs.len);                    // expect: 6

    // break / continue
    out = "";
    for (auto i in 0..10) {
        if (i % 2 == 0) {
            continue;
        }
        if (i > 7) {
            break;
        }
        out += "{i}";
    }
    println(out);                       // expect: 1357

    // ネストと構造体
    List<Point> points = [Point{x: 1, y: 2}, Point{x: 3, y: 4}];
    int sum = 0;
    for (auto p in points) {
        for (auto k in 0..2) {
            sum += p.x * k + p.y;
        }
    }
    println(sum);                       // expect: 16

    // auto の変数
    auto f = 1.5;
    auto word = "hi";
    auto list = [1.0, 2.0];
    println(f + list[1]);               // expect: 3.5
    println(word);                      // expect: hi
    return 0;
}
