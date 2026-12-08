// string: 変数・引数・フィールド・連結・比較・長さ
struct Person {
    string name;
    int age = 0;

    string greeting() const => "Hello, " + name + "!";
}

string repeat(string s, int times) {
    string result = "";
    for (int i = 0; i < times; i++) {
        result += s;
    }
    return result;
}

int main() {
    string a = "kirsch";
    string b = a;
    println(b);                                 // expect: kirsch
    println(a + " " + "lang");                  // expect: kirsch lang
    println(a.len);                             // expect: 6
    println("héllo".len);                       // expect: 6
    println(a == "kirsch");                     // expect: true
    println(a != b);                            // expect: false
    println("apple" < "banana");                // expect: true
    println("" + "");                           // expect:

    Person p = Person{name: "Alice", age: 30};
    println(p.greeting());                      // expect: Hello, Alice!

    // SSO に収まらない長い文字列
    string long = repeat("abcdefghij", 5);
    println(long.len);                          // expect: 50
    string copy = long;
    copy += "!";
    println(long.len);                          // expect: 50
    println(copy.len);                          // expect: 51
    println(repeat("ab", 3));                   // expect: ababab
    println("tab\tquote\"end");                 // expect: tab	quote"end
    return 0;
}
