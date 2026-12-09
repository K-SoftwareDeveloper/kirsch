// 複数のモジュールに分かれたプログラム（入口は src/main.ks）
import geometry.vec;
import util.text { show, Counter };
import util.text;

void main() {
    vec.Vec2 a = vec.Vec2{1, 2};
    vec.Vec2 b = a + vec.Vec2{x: 3, y: 4};
    println(show(b));                           // expect: (4, 6)
    println(vec.dot(a, b));                     // expect: 16
    println(text.dot(5));                       // expect: 25
    println(show(vec.scaled(a)));               // expect: (10, 20)
    Counter c = Counter();
    c.bump();
    c.bump();
    println(c.value());                         // expect: 2
    vec.Dir d = vec.Dir.Down;
    println(d == vec.Dir.Up);                   // expect: false
}
