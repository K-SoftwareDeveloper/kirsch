// 型引数の制約の誤り
interface Shape {
    f64 area() const;
};
interface Named {
    string name() const;
};
struct Point {
    int x;
};
struct OnlyEq {
    int v;
    bool operator==(OnlyEq o) const => v == o.v;
};

T max<T: Comparable>(T a, T b) => a;
bool same<T: Equatable>(T a, T b) => a == b;
f64 area<T: Shape>(T s) => s.area();

// 制約が見つからない・interface でない・2 回書いた
void f1<T: Hashable>(T x) {}     // expect-error: E0351
void f2<T: Point>(T x) {}        // expect-error: E0351
void f3<T: Shape + Shape>(T x) {} // expect-error: E0351

// 制約のない操作は宣言の時点でエラー
bool g1<T>(T a, T b) => a == b;  // expect-error: E0304
bool g2<T: Equatable>(T a, T b) => a < b; // expect-error: E0304
string g3<T: Shape>(T s) => s.name(); // expect-error: E0322
bool g4<T>(List<T> xs, T x) => xs.contains(x); // expect-error: E0304

class Sorted<T: Comparable> {
    List<T> items = [];
};

void main() {
    auto a = max(Point{1}, Point{2});   // expect-error: E0352
    auto b = max([1], [2]);             // expect-error: E0352
    auto c = max(OnlyEq{1}, OnlyEq{2}); // expect-error: E0352
    bool d = same(true, false);
    bool e = same([1], [1]);            // expect-error: E0352
    f64 g = area(5);                    // expect-error: E0352
    Sorted<Point> h = Sorted();         // expect-error: E0352
    auto i = Sorted<bool>();            // expect-error: E0352
}
