// 関数: 宣言前の呼び出し、相互再帰、引数、早期 return
bool is_even(u32 n) {
    if (n == 0) {
        return true;
    }
    return is_odd(n - 1);
}

bool is_odd(u32 n) {
    if (n == 0) {
        return false;
    }
    return is_even(n - 1);
}

int gcd(int a, int b) {
    if (b == 0) {
        return a;
    }
    return gcd(b, a % b);
}

i64 factorial(i64 n) {
    i64 result = 1;
    for (i64 i = 2; i <= n; i++) {
        result *= i;
    }
    return result;
}

void greet() {
    println("hi");
}

void main() {
    greet();                 // expect: hi
    if (is_even(10)) {
        println("10 is even"); // expect: 10 is even
    }
    if (is_odd(7)) {
        println("7 is odd");   // expect: 7 is odd
    }
    println(gcd(48, 18));    // expect: 6
    println(factorial(20));  // expect: 2432902008176640000
}
