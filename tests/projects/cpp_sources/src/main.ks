// src/ の .cpp（C++ のソース）と一緒にビルドする
import text.loud;

void main() {
    println(loud.loud("hi"));               // expect: HI!HI!
    println(loud.shout("kirsch"));          // expect: KIRSCH!
    println(loud.count());                  // expect: 3
}
