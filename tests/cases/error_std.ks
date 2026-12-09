// 標準ライブラリの誤用
import std.math;
import std.nothing;            // expect-error: E0013
import std.math { cube };      // expect-error: E0300

void main() {
    f64 x = io.read_line();    // expect-error: E0300
    string s = "abc";
    int n = s.trim();          // expect-error: E0303
}

void overloads() {
    int a = math.min(1, 2.0);  // expect-error: E0303
}
