// 手元のディレクトリにあるパッケージに依存する（kirsch.toml の [dependencies]）
import textutil;
import textutil.fmt.pad;
import textutil { Joiner };

void main() {
    println(textutil.boxed("ab"));              // expect: [   ab]
    println(pad.left("7", 3));                  // expect:   7
    Joiner j = Joiner(", ");
    j.add("a");
    j.add("b");
    j.add("c");
    println(j.result());                        // expect: a, b, c
}
