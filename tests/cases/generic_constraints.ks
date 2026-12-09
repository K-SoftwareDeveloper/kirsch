// 型引数の制約: 組み込みの Equatable / Comparable と interface（静的に呼ぶ）
interface Shape {
    f64 area() const;
    string name() const;
};

struct Square : Shape {
    f64 side;
    f64 area() const => side * side;
    string name() const => "square";
};

class Circle : Shape {
    f64 r;
    public Circle(f64 r) { this.r = r; }
    public f64 area() const => 3.0 * r * r;
    public string name() const => "circle";
};

// operator== と operator< を定義した struct は Comparable
struct Version {
    int major;
    int minor;
    bool operator==(Version o) const => major == o.major && minor == o.minor;
    bool operator<(Version o) const => major < o.major || (major == o.major && minor < o.minor);
};

T max<T: Comparable>(T a, T b) {
    if (a > b) {
        return a;
    }
    return b;
}

bool between<T: Comparable>(T x, T lo, T hi) => lo <= x && x <= hi && !(x < lo) && x >= lo;

int index_of<T: Equatable>(List<T> xs, T x) {
    for (int i = 0; i < xs.len; i++) {
        if (xs[i] == x) {
            return i;
        }
    }
    return -1;
}

f64 total_area<T: Shape>(List<T> shapes) {
    f64 sum = 0.0;
    for (auto s in shapes) {
        sum += s.area();
    }
    return sum;
}

string describe<T: Shape>(T s) => "{s.name()}: {s.area()}";

class SortedList<T: Comparable> {
    List<T> items = [];

    public void insert(T v) {
        List<T> out = [];
        bool done = false;
        for (auto x in items) {
            if (!done && v < x) {
                out.push(v);
                done = true;
            }
            out.push(x);
        }
        if (!done) {
            out.push(v);
        }
        items = out;
    }

    public T first() => items[0];
    public bool has(T v) const => items.contains(v);
};

void main() {
    println(max(3, 7));                         // expect: 7
    println(max("pear", "apple"));              // expect: pear
    println(max(Version{1, 2}, Version{1, 10}).minor); // expect: 10
    println(between(2.5, 1.0, 3.0));            // expect: true
    println(between('z', 'a', 'c'));            // expect: false
    println(index_of(["a", "b", "c"], "c"));    // expect: 2
    println(index_of([Version{1, 0}, Version{2, 0}], Version{2, 0})); // expect: 1
    println([Version{1, 0}].contains(Version{1, 0})); // expect: true

    // struct の値も class のオブジェクトも、interface の値も渡せる
    println(total_area([Square{2.0}, Square{3.0}])); // expect: 13.0
    println(total_area([Circle(1.0)]));         // expect: 3.0
    List<Shape> mixed = [Square{1.0}, Circle(1.0)];
    println(total_area(mixed));                 // expect: 4.0
    println(describe(Square{2.0}));             // expect: square: 4.0
    println(describe(Circle(2.0)));             // expect: circle: 12.0

    auto s = SortedList<int>();
    s.insert(5);
    s.insert(1);
    s.insert(3);
    println(s.first());                         // expect: 1
    println(s.has(3));                          // expect: true
    println(s.has(4));                          // expect: false
}
