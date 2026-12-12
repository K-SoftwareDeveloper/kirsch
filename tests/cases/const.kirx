// const 変数
int twice(int x) {
    const int result = x * 2;
    return result;
}

void main() {
    const int a = 10;
    const f64 pi = 3.14159;
    println(a + 1);          // expect: 11
    println(pi);             // expect: 3.14159
    println(twice(a));       // expect: 20
    for (int i = 0; i < 2; i++) {
        const int sq = i * i;
        println(sq);         // expect: 0
                             // expect: 1
    }
}
