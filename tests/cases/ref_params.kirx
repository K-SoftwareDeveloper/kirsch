// ref 引数: 呼び出し元の変数を書き換える
void increment(ref int x) {
    x++;
}

void swap(ref int a, ref int b) {
    int t = a;
    a = b;
    b = t;
}

struct Vec2 {
    f64 x = 0.0;
    f64 y = 0.0;

    void reset() {
        clear(ref x);
        clear(ref this.y);
    }
}

void clear(ref f64 value) => value = 0.0;

void scale(ref Vec2 v, f64 s) {
    v.x *= s;
    v.y *= s;
}

int add_twice(ref int total, int value) {
    total += value;
    increment(ref total);
    return total;
}

int main() {
    int n = 1;
    increment(ref n);
    println(n);                         // expect: 2

    int a = 10;
    int b = 20;
    swap(ref a, ref b);
    println(a);                         // expect: 20
    println(b);                         // expect: 10

    Vec2 v = Vec2{1.0, 2.0};
    scale(ref v, 3.0);
    println(v.y);                       // expect: 6.0
    clear(ref v.x);
    println(v.x);                       // expect: 0.0
    v.reset();
    println(v.y);                       // expect: 0.0

    int total = 0;
    // 引数は左から順に評価する（ref で渡した total の書き換えも順に起こる）
    println(add_twice(ref total, 5) + add_twice(ref total, 1));  // expect: 14
    println(total);                     // expect: 8
    return 0;
}
