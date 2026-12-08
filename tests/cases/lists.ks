// List<T>: リテラル、添字アクセス、len / push / pop / clear / contains、COW
struct Point {
    int x = 0;
    int y = 0;

    void move_by(int dx) {
        x += dx;
    }
}

int sum(List<int> xs) {
    int total = 0;
    for (int i = 0; i < xs.len; i++) {
        total += xs[i];
    }
    return total;
}

void append_twice(ref List<int> xs, int value) {
    xs.push(value);
    xs.push(value);
}

int main() {
    List<int> xs = [1, 2, 3];
    println(xs.len);                    // expect: 3
    println(xs[0] + xs[2]);             // expect: 4
    xs[1] = 20;
    xs[1] += 1;
    xs[0]++;
    println(sum(xs));                   // expect: 26

    // コピーは独立した値として振る舞う
    List<int> copy = xs;
    copy.push(100);
    println(xs.len);                    // expect: 3
    println(copy.len);                  // expect: 4
    println(copy.pop());                // expect: 100

    append_twice(ref xs, 7);
    println(xs.len);                    // expect: 5
    println(xs.contains(7));            // expect: true
    println(xs.contains(8));            // expect: false

    List<i64> big = [];
    big.push(10000000000);
    println(big[0]);                    // expect: 10000000000
    big.clear();
    println(big.len);                   // expect: 0

    List<List<int>> grid = [[1, 2], [3]];
    grid[1].push(4);
    grid[0][1] = 5;
    println(grid[0][1] + grid[1][1]);   // expect: 9

    List<Point> points = [Point{x: 1}, Point{x: 2, y: 3}];
    points[0].x = 10;
    points[1].move_by(5);
    println("{points[0].x} {points[1].x} {points[1].y}");  // expect: 10 7 3

    List<string> words = "the quick brown fox".split(" ");
    println(words.len);                 // expect: 4
    println(words[3]);                  // expect: fox
    println("seafood".contains("foo")); // expect: true
    List<f64> fs = [1.5, 2];
    println(fs[1]);                     // expect: 2.0
    return 0;
}
