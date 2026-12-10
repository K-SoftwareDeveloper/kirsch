// C++ との連携（docs/spec.md §9）。C++ の宣言を `extern cpp` に書いて使う
import cpp "<cmath>";
import cpp "<string>";
import cpp "cpp_interop.hpp";

extern cpp "std" {
    f64 sqrt(f64 x);
    i32 stoi(string s);
}

extern cpp "demo" {
    string greet(string name);
    string version();
    i64 twice(i64 n);
    void bump(ref i32 n);
    usize count_bytes(*const u8 s);

    struct Counter {
        i32 count;
        static i32 limit;
        Counter(string label);
        Counter(string label, i32 start);
        void add(i32 n);
        string describe() const;
        static Counter named(string name);
        bool operator==(Counter other) const;
        Counter operator+(Counter other) const;
    }
}

struct Bytes {
    u8 a;
    u8 b;
    u8 nul;
}

// C++ の型はフィールドや引数にも使える
struct Pair {
    Counter left;
    Counter right;
}

i32 total(Pair p) => p.left.count + p.right.count;

void main() {
    // C++ の関数（std の関数も）
    println(sqrt(16.0));                    // expect: 4.0
    println(stoi("41") + 1);                // expect: 42
    println(greet("kirsch"));               // expect: hello, kirsch
    println(version());                     // expect: 1.2
    println(twice(21));                     // expect: 42
    i32 n = 1;
    bump(ref n);
    println(n);                             // expect: 2

    // C++ の型: コンストラクタ、メソッド、static メソッド、フィールド、演算子
    Counter c = Counter("apples", 3);
    c.add(4);
    println(c.describe());                  // expect: apples=7
    c.count = 10;
    println(c.count);                       // expect: 10
    println(Counter.limit);                 // expect: 100
    Counter z = Counter.named("zero");
    println(z.describe());                  // expect: zero=0
    println(Counter("x", 10) == c);         // expect: true
    println((c + Counter("b", 2)).describe()); // expect: apples+b=12

    // 値として扱う（コピーは別の値）
    Counter copy = c;
    copy.add(1);
    println(c.count);                       // expect: 10
    println(copy.count);                    // expect: 11
    println(total(Pair{c, copy}));          // expect: 21

    // 関数の値にもできる
    fn(f64) -> f64 root = sqrt;
    println(root(9.0));                     // expect: 3.0

    // 生ポインタを受け渡す C++ の関数は unsafe の中で呼ぶ（`*u8` は char* にも渡せる）
    Bytes bytes = Bytes{104, 105, 0};
    unsafe {
        println(count_bytes(cast<*const u8>(&bytes))); // expect: 2
    }
}
