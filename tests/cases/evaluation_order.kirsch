// 式は左から右に評価する
int trace(int x) {
    println(x);
    return x;
}

int combine(int a, int b, int c) {
    return a * 100 + b * 10 + c;
}

void main() {
    println(trace(1) - trace(2));
    // expect: 1
    // expect: 2
    // expect: -1
    println(combine(trace(3), trace(4), trace(5)));
    // expect: 3
    // expect: 4
    // expect: 5
    // expect: 345
    int n = 1;
    println((n = 5) + n); // expect: 10
}
