// 文字列補間・書式指定・raw 文字列・複数行の文字列
struct Vec2 {
    f64 x = 0.0;
    f64 y = 0.0;
}

int next(ref int counter) {
    counter++;
    return counter;
}

int main() {
    string name = "kirsch";
    int age = 3;
    f64 pi = 3.14159265;
    println("Hello, {name}! You are {age} years old.");    // expect: Hello, kirsch! You are 3 years old.
    println("pi = {pi:.2}");                                // expect: pi = 3.14
    println("{1.0} {true} {'k'} {-5i8}");                  // expect: 1.0 true k -5
    println("[{age:>4}] [{age:<4}] [{age:^5}] [{age:04}]"); // expect: [   3] [3   ] [  3  ] [0003]
    println("{255:x} {255:X} {5:b} {8:o} {age:+}");        // expect: ff FF 101 10 +3
    println("[{name:*>8}] [{'k':>2}]");                     // expect: [**kirsch] [ k]
    println("{pi:e} {1e20}");                               // expect: 3.141593e+00 1e+20
    Vec2 v = Vec2{1.5, 2.0};
    println("v = ({v.x}, {Vec2{y: 3.0}.y})");               // expect: v = (1.5, 3.0)
    println("{name + "!"} {"{age}"}");                      // expect: kirsch! 3
    println("braces: \{ \} {age}");                         // expect: braces: { } 3
    println("{age}{age}");                                  // expect: 33
    // 値は左から順に評価する
    int c = 0;
    println("{next(ref c)} {next(ref c)} {c}");             // expect: 1 2 2
    println(r"C:\path\{name}");                             // expect: C:\path\{name}
    string s = """
        line 1
          indented
        last {age}
        """;
    println(s);
    // expect: line 1
    // expect:   indented
    // expect: last 3
    println("""quote " and "" inside""");                   // expect: quote " and "" inside
    println(r"""raw \n {x}""");                             // expect: raw \n {x}
    return 0;
}
