// サンプル: 2次元ベクトルの計算（struct・演算子・List・範囲 for・T?・文字列補間）
struct Vec2 {
    f64 x = 0.0;
    f64 y = 0.0;

    Vec2 operator+(Vec2 o) const => Vec2{x + o.x, y + o.y};

    Vec2 operator-(Vec2 o) const => Vec2{x - o.x, y - o.y};

    Vec2 operator*(f64 s) const => Vec2{x * s, y * s};

    Vec2 operator-() const => Vec2{-x, -y};

    bool operator==(Vec2 o) const => x == o.x && y == o.y;

    f64 dot(Vec2 o) const => x * o.x + y * o.y;

    // 外積の z 成分（正なら o は反時計回りの側にある）
    f64 cross(Vec2 o) const => x * o.y - y * o.x;

    f64 length() const => sqrt(dot(this));

    Vec2 normalized() const {
        f64 len = length();
        if (len == 0.0) {
            return this;
        }
        return this * (1.0 / len);
    }

    // 反時計回りに 90 度回す
    Vec2 perpendicular() const => Vec2{-y, x};

    string text() const => "({x:.2}, {y:.2})";
}

// ニュートン法の平方根
f64 sqrt(f64 v) {
    if (v <= 0.0) {
        return 0.0;
    }
    f64 guess = 1.0;
    if (v > 1.0) {
        guess = v;
    }
    for (auto i in 0..60) {
        guess = (guess + v / guess) / 2.0;
    }
    return guess;
}

Vec2 centroid(List<Vec2> points) {
    Vec2 sum = Vec2{};
    for (auto p in points) {
        sum = sum + p;
    }
    return sum * (1.0 / f64(points.len));
}

// 多角形の面積（座標の公式。頂点は反時計回りなら正）
f64 signed_area(List<Vec2> polygon) {
    f64 twice = 0.0;
    for (auto i in 0..polygon.len) {
        Vec2 a = polygon[i];
        Vec2 b = polygon[(i + 1) % polygon.len];
        twice += a.cross(b);
    }
    return twice / 2.0;
}

f64 perimeter(List<Vec2> polygon) {
    f64 total = 0.0;
    for (auto i in 0..polygon.len) {
        total += (polygon[(i + 1) % polygon.len] - polygon[i]).length();
    }
    return total;
}

// target に一番近い点。points が空なら null
Vec2? closest(List<Vec2> points, Vec2 target) {
    Vec2? best = null;
    f64 best_distance = 0.0;
    for (auto p in points) {
        f64 d = (p - target).length();
        if (best == null || d < best_distance) {
            best = p;
            best_distance = d;
        }
    }
    return best;
}

int main() {
    Vec2 a = Vec2{3.0, 4.0};
    Vec2 b = Vec2{x: 1.0, y: -2.0};

    println((a + b).text());            // expect: (4.00, 2.00)
    println((a - b).text());            // expect: (2.00, 6.00)
    println((a * 2.0).text());          // expect: (6.00, 8.00)
    println((-b).text());               // expect: (-1.00, 2.00)
    println(a.dot(b));                  // expect: -5.0
    println(a.cross(b));                // expect: -10.0
    println(a.length());                // expect: 5.0
    println(a.normalized().text());     // expect: (0.60, 0.80)
    println(a.perpendicular().text());  // expect: (-4.00, 3.00)
    println(a.dot(a.perpendicular()));  // expect: 0.0
    println(a + b == Vec2{4.0, 2.0});   // expect: true

    List<Vec2> square = [Vec2{0.0, 0.0}, Vec2{2.0, 0.0}, Vec2{2.0, 2.0}, Vec2{0.0, 2.0}];
    println(centroid(square).text());   // expect: (1.00, 1.00)
    println(signed_area(square));       // expect: 4.0
    println(perimeter(square));         // expect: 8.0

    List<Vec2> triangle = [Vec2{0.0, 0.0}, Vec2{0.0, 3.0}, Vec2{4.0, 0.0}];
    println(signed_area(triangle));     // expect: -6.0
    println("{perimeter(triangle):.3}");    // expect: 12.000

    // 点を動かす: List の要素を書き換える
    List<Vec2> moved = triangle;
    for (auto i in 0..moved.len) {
        moved[i] = moved[i] + Vec2{1.0, 1.0};
    }
    println(moved[2].text());           // expect: (5.00, 1.00)
    println(triangle[2].text());        // expect: (4.00, 0.00)

    if (Vec2 p = closest(square, Vec2{1.8, 2.5})) {
        println("一番近い点: {p.text()}");  // expect: 一番近い点: (2.00, 2.00)
    }
    List<Vec2> none = [];
    println(closest(none, a) == null);  // expect: true
    return 0;
}
