// RAII: class のオブジェクトは、最後の参照が消えた瞬間に必ずデストラクタが走る
class Tracer {
    private string name;

    public Tracer(string name) {
        this.name = name;
        println("+{name}");
    }

    public ~Tracer() {
        println("-{name}");
    }
};

class Pair {
    public Tracer first;
    public Tracer second;
};

Tracer make(string name) {
    Tracer t = Tracer(name);
    println("made {name}");
    return t;
}

void early(bool stop) {
    Tracer a = Tracer("a");
    if (stop) {
        return;
    }
    Tracer b = Tracer("b");
}

void main() {
    // スコープの終わりで、宣言と逆の順に壊れる
    {
        Tracer x = Tracer("x"); // expect: +x
        Tracer y = Tracer("y"); // expect: +y
        println("in scope");    // expect: in scope
    }
    // expect: -y
    // expect: -x

    // 途中で return しても壊れる
    early(true);  // expect: +a
    // expect: -a
    early(false); // expect: +a
    // expect: +b
    // expect: -b
    // expect: -a

    // ループの繰り返しごと、break / continue でも壊れる
    for (auto i in 0..3) {
        Tracer t = Tracer("loop{i}");
        if (i == 1) {
            continue;
        }
        if (i == 2) {
            break;
        }
        println("body{i}");
    }
    // expect: +loop0
    // expect: body0
    // expect: -loop0
    // expect: +loop1
    // expect: -loop1
    // expect: +loop2
    // expect: -loop2

    // 一時的な値は、その文の終わりで壊れる
    Tracer("temp"); // expect: +temp
    // expect: -temp

    // 関数から返したオブジェクトは、受け取った変数が生きている間は壊れない
    {
        Tracer r = make("r"); // expect: +r
        // expect: made r
        println("got r"); // expect: got r
    } // expect: -r

    // 代入すると、前に指していたオブジェクトはすぐに壊れる
    Tracer v = Tracer("v1"); // expect: +v1
    v = Tracer("v2");        // expect: +v2
    // expect: -v1

    // 共有している間は壊れない
    Tracer w = v;
    v = Tracer("v3"); // expect: +v3
    println("w still alive"); // expect: w still alive
    w = v; // expect: -v2

    // フィールドのオブジェクトは、持ち主が壊れるときに、宣言と逆の順に壊れる
    {
        Pair p = Pair(Tracer("p1"), Tracer("p2")); // expect: +p1
        // expect: +p2
    }
    // expect: -p2
    // expect: -p1

    // リストの要素も、リストから取り除くと壊れる
    List<Tracer> list = [Tracer("l1"), Tracer("l2")]; // expect: +l1
    // expect: +l2
    list.pop(); // expect: -l2
    list.clear(); // expect: -l1

    // T? に null を入れると壊れる
    Tracer? maybe = Tracer("m"); // expect: +m
    maybe = null; // expect: -m

    // defer はデストラクタと同じく、宣言と逆の順に実行する
    {
        Tracer d = Tracer("d"); // expect: +d
        defer println("defer");
    }
    // expect: defer
    // expect: -d
    println("end"); // expect: end
} // expect: -v3
