// M1 のサンプル: FizzBuzz（1 から 15 まで）
void fizzbuzz(int n) {
    for (int i = 1; i <= n; i++) {
        if (i % 15 == 0) {
            println("FizzBuzz");
        } else if (i % 3 == 0) {
            println("Fizz");
        } else if (i % 5 == 0) {
            println("Buzz");
        } else {
            println(i);
        }
    }
}

void main() {
    fizzbuzz(15);
    // expect: 1
    // expect: 2
    // expect: Fizz
    // expect: 4
    // expect: Buzz
    // expect: Fizz
    // expect: 7
    // expect: 8
    // expect: Fizz
    // expect: Buzz
    // expect: 11
    // expect: Fizz
    // expect: 13
    // expect: 14
    // expect: FizzBuzz
}
