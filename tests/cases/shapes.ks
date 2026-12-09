// M3 のサンプル: 図形クラスの継承と面積の計算
// 基底 class の virtual のメソッドを派生 class で override し、基底 class の値として扱う

class Shape {
    protected string label;

    public Shape(string label) {
        this.label = label;
    }

    public virtual double area() const => 0.0;

    public virtual string kind() const => "shape";

    // 非仮想のメソッドから virtual のメソッドを呼ぶと、実際の class のものが呼ばれる
    public string describe() const => "{kind()} {label}: {area():.2f}";
};

class Circle : Shape {
    private double radius;

    public Circle(string label, double radius) {
        super(label);
        this.radius = radius;
    }

    public override double area() const => 3.14159 * radius * radius;

    public override string kind() const => "circle";
};

class Rect : Shape {
    protected double width;
    protected double height;

    public Rect(string label, double width, double height) {
        super(label);
        this.width = width;
        this.height = height;
    }

    public override double area() const => width * height;

    public override string kind() const => "rect";
};

// 正方形は長方形の一種。area は Rect のものをそのまま使う
class Square : Rect {
    public Square(string label, double side) {
        super(label, side, side);
    }

    public override string kind() const => "square";
};

class Triangle : Shape {
    private double base;
    private double height;

    public Triangle(string label, double base, double height) {
        super(label);
        this.base = base;
        this.height = height;
    }

    public override double area() const => base * height / 2.0;

    public override string kind() const => "triangle";
};

double total_area(List<Shape> shapes) {
    double total = 0.0;
    for (Shape s in shapes) {
        total += s.area();
    }
    return total;
}

Shape? largest(List<Shape> shapes) {
    Shape? best = null;
    for (Shape s in shapes) {
        if (Shape b = best) {
            if (s.area() <= b.area()) {
                continue;
            }
        }
        best = s;
    }
    return best;
}

void main() {
    List<Shape> shapes = [
        Circle("a", 1.0),
        Rect("b", 2.0, 3.0),
        Square("c", 2.5),
        Triangle("d", 4.0, 5.0),
        Circle("e", 0.5),
    ];
    for (Shape s in shapes) {
        println(s.describe());
    }
    // expect: circle a: 3.14
    // expect: rect b: 6.00
    // expect: square c: 6.25
    // expect: triangle d: 10.00
    // expect: circle e: 0.79
    println("total: {total_area(shapes):.2f}"); // expect: total: 26.18

    if (Shape s = largest(shapes)) {
        println("largest: {s.describe()}"); // expect: largest: triangle d: 10.00
    }
    println(largest([])?.describe() ?? "none"); // expect: none

    // 種類ごとの数と面積の合計
    Map<string, int> counts = [];
    Map<string, double> areas = [];
    for (Shape s in shapes) {
        counts[s.kind()] = (counts.get(s.kind()) ?? 0) + 1;
        areas[s.kind()] = (areas.get(s.kind()) ?? 0.0) + s.area();
    }
    for (auto (kind, n) in counts) {
        println("{kind}: {n} ({areas[kind]:.2f})");
    }
    // expect: circle: 2 (3.93)
    // expect: rect: 1 (6.00)
    // expect: square: 1 (6.25)
    // expect: triangle: 1 (10.00)
}
