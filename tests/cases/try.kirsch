// `?`: Err / null をそのまま関数から返し、Ok / 値があれば中の値を取り出す
class Log {
    public string name;

    public Log(string name) {
        this.name = name;
    }

    ~Log() {
        println("drop {name}");
    }
}

Result<int, string> parse_int(string s) {
    return match (s) {
        "1" => Ok(1),
        "2" => Ok(2),
        "10" => Ok(10),
        _ => Err("not a number: {s}"),
    };
}

// 式の途中の `?`（左のオペランドを先に評価する）
Result<int, string> add(string a, string b) {
    return Ok(parse_int(a)? + parse_int(b)?);
}

Result<void, string> check(int n) {
    if (n > 5) {
        return Err("too big: {n}");
    }
    return Ok();
}

// 値のない Result の `?` は文として書く
Result<int, string> checked_double(string s) {
    int n = parse_int(s)?;
    check(n)?;
    return Ok(n * 2);
}

// `?` で返すときも、スコープの中のオブジェクトを解放する
Result<int, string> with_log(string s) {
    Log log = Log("with_log");
    int n = parse_int(s)?;
    println("parsed {n}");
    return Ok(n);
}

// T? の `?`
int? first_even(List<int> xs) {
    for (int x in xs) {
        if (x % 2 == 0) {
            return x;
        }
    }
    return null;
}

int? half_of_first_even(List<int> xs) {
    int e = first_even(xs)?;
    return e / 2;
}

void show(Result<int, string> r) {
    match (r) {
        Ok(v) => println("ok {v}"),
        Err(e) => println("err {e}"),
    }
}

void main() {
    show(add("1", "2"));    // expect: ok 3
    show(add("1", "x"));    // expect: err not a number: x
    show(add("y", "x"));    // expect: err not a number: y
    show(checked_double("2"));  // expect: ok 4
    show(checked_double("10")); // expect: err too big: 10
    show(with_log("2"));
    // expect: parsed 2
    // expect: drop with_log
    // expect: ok 2
    show(with_log("z"));
    // expect: drop with_log
    // expect: err not a number: z
    println(half_of_first_even([1, 3, 8, 4]) ?? -1); // expect: 4
    println(half_of_first_even([1, 3]) ?? -1);       // expect: -1
}
