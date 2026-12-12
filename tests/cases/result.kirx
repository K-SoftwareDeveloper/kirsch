// Result<T, E>: Ok / Err で値を作り、match で取り出す
enum ParseError {
    Empty,
    BadChar(char c),
    Overflow,
}

struct Point {
    int x;
    int y;
}

Result<int, ParseError> parse_digits(List<char> s) {
    if (s.len == 0) {
        return Err(ParseError.Empty);
    }
    int value = 0;
    for (char c in s) {
        if (c < '0' || c > '9') {
            return Err(ParseError.BadChar(c));
        }
        if (value > 100000) {
            return Err(ParseError.Overflow);
        }
        value = value * 10 + (int(u32(c)) - 48);
    }
    return Ok(value);
}

string describe(Result<int, ParseError> r) {
    return match (r) {
        Ok(0) => "zero",
        Ok(n) => "ok {n}",
        Err(Empty) => "empty",
        Err(BadChar(c)) => "bad char {c}",
        Err(Overflow) => "overflow",
    };
}

// 成功したときに値のない Result
Result<void, string> check_positive(int n) {
    if (n <= 0) {
        return Err("not positive: {n}");
    }
    return Ok();
}

Result<Point, string> make_point(int x, int y) {
    Result<Point, string> r = Ok(Point{x: x, y: y});
    return r;
}

void main() {
    println(describe(parse_digits(['1', '2', '3'])));                // expect: ok 123
    println(describe(parse_digits(['0'])));                          // expect: zero
    println(describe(parse_digits([])));                             // expect: empty
    println(describe(parse_digits(['1', '2', 'a'])));                // expect: bad char a
    println(describe(parse_digits(['9', '9', '9', '9', '9', '9', '9']))); // expect: overflow

    match (check_positive(5)) {
        Ok => println("positive"), // expect: positive
        Err(msg) => println(msg),
    }
    match (check_positive(-2)) {
        Ok() => println("positive"),
        Err(msg) => println(msg), // expect: not positive: -2
    }

    match (make_point(3, 4)) {
        Ok(p) => println(p.x + p.y), // expect: 7
        Err(_) => println("error"),
    }

    // リスト・T? の中の Result
    List<Result<int, string>> results = [Ok(1), Err("bad"), Ok(3)];
    int sum = 0;
    for (Result<int, string> r in results) {
        sum += match (r) {
            Ok(v) => v,
            Err(_) => 0,
        };
    }
    println(sum); // expect: 4
    Result<int, string>? maybe = Err("x");
    if (Result<int, string> r = maybe) {
        match (r) {
            Ok(v) => println(v),
            Err(e) => println("err {e}"), // expect: err x
        }
    }
}
