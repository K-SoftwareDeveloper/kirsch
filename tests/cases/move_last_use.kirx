// 最後の使用でのムーブ最適化。値を移しても動きが変わらないことを確かめる
struct Bag {
    string name;
    List<string> items;
};

List<string> with(List<string> xs, string x) {
    List<string> out = xs;
    out.push(x);
    return out;
}

Bag make(string name, List<string> items) => Bag{name, items};

class Noisy {
    string name;
    public Noisy(string name) { this.name = name; }
    ~Noisy() { println("drop {name}"); }
}

void keep(Noisy n) {}

void main() {
    // 後で使う変数はコピーする
    List<string> xs = ["a"];
    List<string> ys = xs;
    xs.push("b");
    println("{xs.len} {ys.len}");               // expect: 2 1

    // ループの中で使う変数は、次の周回でも使う
    string s = "x";
    List<string> zs = [];
    for (int i = 0; i < 3; i++) {
        zs = with(zs, s);
    }
    println("{zs.len} {s}");                    // expect: 3 x

    Bag b = make("bag", zs);
    println("{b.name} {b.items.len} {zs.len}"); // expect: bag 3 3

    // 片方の枝だけで使う
    string u = "u";
    if (zs.len > 5) {
        Bag c = Bag{u, []};
        println(c.name);
    } else {
        println(u);                             // expect: u
    }

    // class の値は移さない（デストラクタはスコープの終わりで走る）
    Noisy n = Noisy("n");
    {
        Noisy m = n;
        keep(m);
    }
    println("end");                             // expect: end
}
// expect: drop n
