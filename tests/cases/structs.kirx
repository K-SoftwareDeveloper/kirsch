// struct: フィールド、デフォルト値、リテラル、メソッド、演算子、static メンバ
struct Vec2 {
    f64 x = 0.0;
    f64 y = 0.0;

    static int scaled = 0;

    f64 length_squared() const {
        return x * x + y * y;
    }

    void scale(f64 s) {
        x *= s;
        this.y *= s;
        scaled++;
    }

    Vec2 operator+(Vec2 o) const {
        return Vec2{x + o.x, y + o.y};
    }

    Vec2 operator*(f64 s) const {
        return Vec2{x * s, y * s};
    }

    Vec2 operator-() const {
        return Vec2{-x, -y};
    }

    bool operator==(Vec2 o) const {
        return x == o.x && y == o.y;
    }

    static Vec2 unit_x() {
        return Vec2{x: 1.0};
    }
};

struct Line {
    Vec2 from;
    Vec2 to = Vec2{1.0, 1.0};

    f64 length_squared() const {
        Vec2 d = to + -from;
        return d.length_squared();
    }
};

int next_id() {
    println("next_id");
    return 7;
}

struct Item {
    int id;
    int count = 1;
};

void main() {
    Vec2 v = Vec2{3.0, 4.0};
    println(v.length_squared());        // expect: 25.0
    Vec2 w = Vec2{y: 2.0};
    println(w.x);                       // expect: 0.0
    Vec2 s = v + w * 2.0;
    println(s.y);                       // expect: 8.0
    println((-v).x);                    // expect: -3.0
    println(v == Vec2{3.0, 4.0});       // expect: true
    v.scale(2.0);
    println(v.y);                       // expect: 8.0
    println(Vec2.scaled);               // expect: 1
    Vec2.scaled = 10;
    println(Vec2.scaled);               // expect: 10
    println(Vec2.unit_x().x);           // expect: 1.0
    v += w;
    println(v.y);                       // expect: 10.0

    // 値型なので、代入するとコピーになる
    Vec2 copy = v;
    copy.x = 100.0;
    println(v.x);                       // expect: 6.0

    Line line = Line{from: Vec2{}};
    println(line.length_squared());     // expect: 2.0
    line.to.y = 3.0;
    println(line.to.y);                 // expect: 3.0

    // 名前付き初期化の値は書いた順に評価する
    Item item = Item{count: 2, id: next_id()};   // expect: next_id
    println(item.id + item.count);      // expect: 9
}
