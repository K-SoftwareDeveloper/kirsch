// 自動キャプチャした値型は読み取り専用
struct Point {
    int x;
    void move(int d) { x += d; }
    fn() mover() => () { x += 1; };        // expect-error: E0309
    fn() mover2() => () { move(1); };      // expect-error: E0309
};

class Box {
    int v = 0;
    public fn() ok() => () { v += 1; };    // class の this は書き換えられる
};

void main() {
    int total = 0;
    List<int> xs = [];
    auto p = Point{1};
    auto b = Box();
    auto f1 = () { total += 1; };          // expect-error: E0309
    auto f2 = () { total = 5; };           // expect-error: E0309
    auto f3 = () { xs.push(1); };          // expect-error: E0309
    auto f4 = () { p.move(1); };           // expect-error: E0309
    auto f5 = () { b = Box(); };           // expect-error: E0309
    auto nested = () {
        int inner = 0;
        auto g = () { inner++; };          // expect-error: E0309
    };
}
