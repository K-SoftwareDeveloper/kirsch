// 文字（char）
void main() {
    char c = 'a';
    println(c);                 // expect: a
    println('あ');              // expect: あ
    println('\u{1F600}');       // expect: 😀
    println(u32(c));            // expect: 97
    println(char(65));          // expect: A
    println(c < 'b');           // expect: true
    println(c == 'a');          // expect: true
    println(true);              // expect: true
}
