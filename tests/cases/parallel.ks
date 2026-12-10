// 並列コレクション操作（docs/spec.md §14.3）: par_map / par_filter / par_for_each / par_reduce
import std.thread;

struct Point {
    i64 x;
    i64 y;
}

i64 collatz_steps(i64 n) {
    i64 steps = 0;
    i64 v = n;
    while (v != 1) {
        if (v % 2 == 0) {
            v = v / 2;
        } else {
            v = 3 * v + 1;
        }
        steps++;
    }
    return steps;
}

void main() {
    List<i64> numbers = [];
    for (i64 i = 1; i <= 10000; i++) {
        numbers.push(i);
    }

    // 結果は逐次版と同じ（順も同じ）
    List<i64> steps = numbers.par_map(collatz_steps);
    List<i64> sequential = numbers.map(collatz_steps);
    println(steps.zip(sequential).all(((i64, i64) p) => p.0 == p.1)); // expect: true
    println(steps[26]);                     // expect: 111

    List<i64> evens = numbers.par_filter((i64 n) => n % 2 == 0);
    println(evens.len);                     // expect: 5000
    println(evens[0]);                      // expect: 2

    println(numbers.par_reduce(0, (i64 a, i64 b) => a + b)); // expect: 50005000

    // キャプチャした値（別のスレッドに渡せるもの）を使う
    i64 scale = 3;
    List<Point> points = numbers.par_map((i64 n) => Point{n, n * scale});
    println(points[9].y);                   // expect: 30

    Atomic<i64> total = Atomic<i64>(0);
    numbers.par_for_each((i64 n) {
        i64 before = total.fetch_add(n);
    });
    println(total.load());                  // expect: 50005000

    // 空のリスト・要素 1 つ
    List<i64> none = [];
    println(none.par_map((i64 n) => n + 1).len); // expect: 0
    println([7].par_reduce(0, (int a, int b) => a + b)); // expect: 7

    // スレッドの中から par_map を呼ぶ（入れ子でも止まらない）
    i64 nested = thread.scope((s) {
        auto h = s.spawn(() => numbers.par_map((i64 n) => n * 2).par_reduce(0, (i64 a, i64 b) => a + b));
        return h.join();
    });
    println(nested);                        // expect: 100010000
}
