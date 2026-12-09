// std.math
import std.math;
import std.math { sqrt, max };

void main() {
    println(math.sqrt(16.0));        // expect: 4.0
    println(sqrt(2.0) * sqrt(2.0) > 1.99); // expect: true
    println(math.pow(2.0, 10.0));    // expect: 1024.0
    println(math.floor(2.7));        // expect: 2.0
    println(math.ceil(2.1));         // expect: 3.0
    println(math.round(2.5));        // expect: 3.0
    println(math.abs(-3));           // expect: 3
    println(math.abs(-2.5));         // expect: 2.5
    i64 big = -5000000000;
    println(math.abs(big));          // expect: 5000000000
    println(math.max(big, 0));       // expect: 0
    println(math.min(-1, big));      // expect: -5000000000
    println(math.min(3, 8));         // expect: 3
    println(max(3, 8));              // expect: 8
    println(math.max(1.5, 0.5));     // expect: 1.5
    println(math.pi() > 3.14);       // expect: true
    println(math.sin(0.0));          // expect: 0.0
    println(math.atan2(0.0, 1.0));   // expect: 0.0
}
