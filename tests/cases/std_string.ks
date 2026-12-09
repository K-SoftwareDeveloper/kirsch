// 文字列・文字のメソッド（std.string。import しなくても使える）
import std.string;

void main() {
    string s = "  Hello, World  ";
    println("[" + s.trim() + "]");          // expect: [Hello, World]
    println("[" + s.trim_start() + "]");    // expect: [Hello, World  ]
    println("[" + s.trim_end() + "]");      // expect: [  Hello, World]
    string t = s.trim();
    println(t.starts_with("Hello"));       // expect: true
    println(t.ends_with("x"));             // expect: false
    println(t.find("World") ?? -1);        // expect: 7
    println(t.find("xyz") ?? -1);          // expect: -1
    println("a-b-c".replace("-", "+"));    // expect: a+b+c
    println(t.to_upper());                 // expect: HELLO, WORLD
    println(t.to_lower());                 // expect: hello, world
    println("ab".repeat(3));               // expect: ababab
    println(t.slice(0, 5));                // expect: Hello
    println("".is_empty());                // expect: true
    println("12".parse_int() ?? 0);        // expect: 12
    println("-7".parse_int() ?? 0);        // expect: -7
    println("x1".parse_int() ?? 0);        // expect: 0
    println("2.5".parse_float() ?? 0.0);   // expect: 2.5

    List<string> lines = "one\ntwo\r\nthree\n".lines();
    println(lines.len);                     // expect: 3
    println(lines.join(", "));              // expect: one, two, three
    println("a,b".split(",").join("|"));    // expect: a|b

    // 呼び出しをつなげる
    println("  x y  ".trim().replace(" ", "_").to_upper()); // expect: X_Y

    char c = 'q';
    println(c.is_alpha());                  // expect: true
    println('7'.is_digit());                // expect: true
    println(' '.is_whitespace());           // expect: true
    println(c.to_upper());                  // expect: Q
    println('Z'.to_lower());                // expect: z
    println(c.to_string() + "!");           // expect: q!
}
