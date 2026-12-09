// docs/guide/getting-started.md と docs/reference.md の例をまとめたもの（ドキュメントの例が動くことを確かめる）
import std.math;

struct Vec2 {
    f64 x = 0.0;
    f64 y = 0.0;

    f64 length() const => math.sqrt(x * x + y * y);
    Vec2 operator+(Vec2 o) const => Vec2{x + o.x, y + o.y};
};

enum Shape {
    Circle(f64 radius),
    Rect(f64 w, f64 h),
};

f64 area(Shape s) => match (s) {
    Circle(r) => math.pi() * r * r,
    Rect(w, h) => w * h,
};

class Account {
    string owner;
    i64 balance = 0;

    public Account(string owner) { this.owner = owner; }

    public void deposit(i64 amount) { balance += amount; }
    public i64 get_balance() const => balance;
};

class Greeter {
    public virtual string greet(string name) const => "Hello, {name}";
};

class LoudGreeter : Greeter {
    public LoudGreeter() {}
    public override string greet(string name) const => "HELLO, {name.to_upper()}!";
};

Result<int, string> parse_age(string text) {
    int? n = text.parse_int();
    if (int v = n) {
        if (v < 0) {
            return Err("負の年齢: {v}");
        }
        return Ok(v);
    }
    return Err("数ではない: {text}");
}

Result<int, string> next_age(string text) {
    int age = parse_age(text)?;
    return Ok(age + 1);
}

T largest<T: Comparable>(List<T> xs) {
    T best = xs[0];
    for (auto x in xs) {
        if (x > best) {
            best = x;
        }
    }
    return best;
}

void connect(string host, int port = 80, bool tls = false) {
    println("{host}:{port} tls={tls}");
}

void main() {
    Vec2 v = Vec2{3.0, 4.0} + Vec2{y: 0.0};
    println(v.length()); // expect: 5.0

    List<Shape> shapes = [Shape.Circle(1.0), Shape.Rect(2.0, 3.0)];
    for (auto s in shapes) {
        println("{area(s):.2}"); // expect: 3.14
                                 // expect: 6.00
    }

    Account a = Account("kado");
    Account b = a;
    b.deposit(100);
    println(a.get_balance()); // expect: 100

    Greeter g = LoudGreeter();
    println(g.greet("kirsch")); // expect: HELLO, KIRSCH!

    match (next_age("41")) {
        Ok(n) => println("next: {n}"), // expect: next: 42
        Err(e) => println("error: {e}"),
    }
    println(parse_age("x").is_err()); // expect: true

    List<int> nums = [3, 1, 4, 1, 5];
    println(largest(nums)); // expect: 5
    auto doubled = nums.map((x) => x * 2);
    println(doubled.filter((x) => x > 4).len); // expect: 3
    int total = 0;
    nums.for_each([ref total](int x) { total += x; });
    println(total); // expect: 14

    Map<string, int> counts = [];
    for (auto w in "a b a".split(" ")) {
        counts[w] = (counts.get(w) ?? 0) + 1;
    }
    println(counts["a"]); // expect: 2

    connect("example.com", tls: true); // expect: example.com:80 tls=true
    defer println("bye");
    (int, string) pair = (1, "one");
    println("{pair.0} {pair.1}"); // expect: 1 one
    for (auto i in 0..3) {
        print(i);
    }
    println(""); // expect: 012
}
// expect: bye
