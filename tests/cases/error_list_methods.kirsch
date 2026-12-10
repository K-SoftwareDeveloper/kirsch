// タプルとリストのメソッドの誤り
struct P {
    int x;
};

void main() {
    List<int> xs = [1, 2];
    auto t = (1, "a");
    println(t.2);                               // expect-error: E0322
    t.0 = 5;                                    // expect-error: E0309
    println(xs.0);                              // expect-error: E0322
    List<(int, int, int)> triples = [];
    for (auto (a, b) in triples) {}             // expect-error: E0304

    auto a = xs.map((x) { println(x); });       // expect-error: E0303
    auto b = xs.filter((x) => x + 1);           // expect-error: E0303
    auto c = xs.map(5);                         // expect-error: E0303
    auto d = xs.reduce(0);                      // expect-error: E0307
    auto e = xs.zip(3);                         // expect-error: E0303
    List<P> ps = [];
    auto f = ps.sort();                         // expect-error: E0304
    auto g = xs.any((x, y) => true);            // expect-error: E0353
}
