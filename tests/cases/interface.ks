// interface: 実装する型が持つべきメソッドの一覧。interface の値は参照で、オブジェクトを共有する
interface Shape {
    double area() const;
    string name() const;
};

interface Scalable {
    void scale(double k);
};

// class は interface をいくつでも実装できる
class Circle : Shape, Scalable {
    public double r;

    public double area() const => 3.0 * r * r;
    public string name() const => "circle";
    public void scale(double k) {
        r *= k;
    }
};

// 基底 class で実装したメソッドでも interface を満たせる
class Base {
    public string name() const => "base";
};

class Square : Base, Shape {
    public double side;

    public Square(double side) {
        this.side = side;
    }

    public double area() const => side * side;
};

// struct も interface を実装できる。interface の値にすると、値をコピーして箱に入れる
struct Rect : Shape {
    double w;
    double h;

    double area() const => w * h;
    string name() const => "rect";
};

// オーバーロードしたメソッドの片方だけが interface のメソッドでもよい
interface Named {
    string label(int n) const;
};

class Tagged : Named {
    public string label() const => "tagged";
    public string label(int n) const => "tagged{n}";
};

// virtual のメソッドで実装すると、派生 class の override が interface から呼ばれる
class Animal : Named {
    public virtual string label(int n) const => "animal{n}";
};

class Cat : Animal {
    public override string label(int n) const => "cat{n}";
};

void describe(Shape s) {
    println("{s.name()}: {s.area()}");
}

int main() {
    Circle c = Circle(1.0);
    describe(c);              // expect: circle: 3.0
    Scalable sc = c;
    sc.scale(2.0);            // c と同じオブジェクトを書き換える
    describe(c);              // expect: circle: 12.0

    describe(Square(3.0));    // expect: base: 9.0

    Rect r = Rect{w: 2.0, h: 5.0};
    Shape boxed = r;
    r.w = 100.0;              // 箱の中はコピーなので変わらない
    describe(boxed);          // expect: rect: 10.0
    describe(r);              // expect: rect: 500.0

    List<Shape> shapes = [c, Square(2.0), r];
    double total = 0.0;
    for (Shape s in shapes) {
        total += s.area();
    }
    println("total {total}"); // expect: total 516.0

    Shape? maybe = null;
    println(maybe?.name() ?? "none"); // expect: none
    maybe = r;
    println(maybe?.name() ?? "none"); // expect: rect

    Named n = Tagged();
    println(n.label(3));      // expect: tagged3
    Tagged t = Tagged();
    println(t.label());       // expect: tagged
    Named a = Cat();
    println(a.label(1));      // expect: cat1
    return 0;
}
