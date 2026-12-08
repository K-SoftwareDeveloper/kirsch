// 整数の演算と型
void main() {
    println(7 / 2);     // expect: 3
    println(-7 / 2);    // expect: -3
    println(-7 % 2);    // expect: -1
    println(1 << 10);   // expect: 1024
    println(-16 >> 2);  // expect: -4
    println(6 & 3);     // expect: 2
    println(6 | 3);     // expect: 7
    println(6 ^ 3);     // expect: 5
    println(~0);        // expect: -1

    u8 a = 200;
    u8 b = 55;
    println(a + b);     // expect: 255
    i8 c = -128;
    println(c);         // expect: -128
    u8 d = ~a;
    println(d);         // expect: 55

    i64 big = 9223372036854775807;
    println(big);       // expect: 9223372036854775807
    u64 ubig = 18446744073709551615;
    println(ubig);      // expect: 18446744073709551615

    int x = 10;
    x += 5;
    x *= 2;
    x -= 1;
    x /= 3;
    x %= 4;
    println(x);         // expect: 1
    x <<= 3;
    println(x);         // expect: 8
    println(x++);       // expect: 8
    println(++x);       // expect: 10
    println(x--);       // expect: 10
    println(--x);       // expect: 8
}
