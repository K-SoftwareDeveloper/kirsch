// 関数: `=>` の短い書き方、デフォルト引数、名前付き引数、オーバーロード
int square(int x) => x * x;

void show(int x) => println(x);

int connect(int port = 80, bool tls = false, int retries = 3) {
    int score = port;
    if (tls) {
        score += 1000;
    }
    return score + retries * 10000;
}

int describe(int x) => 1;
int describe(i64 x) => 2;
int describe(f64 x) => 3;
int describe(bool x) => 4;
int describe(int a, int b) => 5;


int next(int value) {
    println(value);
    return value;
}

struct Counter {
    int n = 0;

    int get() const => n;
    void add(int by = 1) {
        n += by;
    }
    void add(f64 by) {
        n += 100;
    }
}

int main() {
    println(square(7));
    show(3);
    println(connect());
    println(connect(8080));
    println(connect(tls: true));
    println(connect(443, retries: 0, tls: true));
    println(describe(1));
    println(describe(10000000000));
    println(describe(1i64));
    println(describe(2.5));
    println(describe(true));
    println(describe(1, 2));
    // 名前付き引数は書いた順に評価する
    println(connect(retries: next(1), port: next(2)));

    Counter c = Counter{};
    c.add();
    c.add(by: 5);
    c.add(1.0);
    println(c.get());
    return 0;
}
// expect: 49
// expect: 3
// expect: 30080
// expect: 38080
// expect: 31080
// expect: 1443
// expect: 1
// expect: 2
// expect: 2
// expect: 3
// expect: 4
// expect: 5
// expect: 1
// expect: 2
// expect: 10002
// expect: 106
