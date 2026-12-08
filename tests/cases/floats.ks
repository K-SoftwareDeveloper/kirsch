// 浮動小数と型変換
f64 area(f64 r) {
    return 3.14159 * r * r;
}

void main() {
    f64 x = 1.5;
    f32 y = 2.25;
    println(x);                 // expect: 1.5
    println(y);                 // expect: 2.25
    println(x * 2);             // expect: 3.0
    println(area(2.0));         // expect: 12.56636
    println(1.0 / 3.0);         // expect: 0.3333333333333333
    println(f32(1) / f32(3));   // expect: 0.33333334
    println(-x);                // expect: -1.5
    f64 big = 1e300;
    println(big * big);         // expect: inf
    println(-big * big);        // expect: -inf
    f64 zero = 0.0;
    println(1.0 / zero);        // expect: inf
    f64 z = 0.1;
    z += 0.2;
    println(z);                 // expect: 0.30000000000000004
    println(x == 1.5);          // expect: true
    println(x < 1.0);           // expect: false

    // 変換
    println(i64(42) * 3);       // expect: 126
    println(i32(-2.7));         // expect: -2
    println(f64(7) / 2.0);      // expect: 3.5
    println(u8(255));           // expect: 255
    i32 n = -1;
    println(i64(n));            // expect: -1
    println(f32(0.1));          // expect: 0.1
}
