// M1 のサンプル: フィボナッチ数（再帰）
i64 fib(i64 n) {
    if (n < 2) {
        return n;
    }
    return fib(n - 1) + fib(n - 2);
}

void main() {
    for (i64 i = 0; i <= 10; i++) {
        println(fib(i));
    }
    // expect: 0
    // expect: 1
    // expect: 1
    // expect: 2
    // expect: 3
    // expect: 5
    // expect: 8
    // expect: 13
    // expect: 21
    // expect: 34
    // expect: 55

    println(fib(30)); // expect: 832040
}
