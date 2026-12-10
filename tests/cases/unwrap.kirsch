// Result / T? の値を取り出すメソッド（取り出せないときは panic する。panic は単体テストで確かめる）
Result<int, string> parse(string s) {
    return match (s) {
        "1" => Ok(1),
        "2" => Ok(2),
        _ => Err("bad: {s}"),
    };
}

Result<void, string> check(bool ok) {
    if (ok) {
        return Ok();
    }
    return Err("failed");
}

void main() {
    Result<int, string> good = parse("2");
    Result<int, string> bad = parse("x");
    println(good.is_ok());        // expect: true
    println(good.is_err());       // expect: false
    println(bad.is_err());        // expect: true
    println(good.unwrap());       // expect: 2
    println(bad.unwrap_err());    // expect: bad: x
    println(good.expect("must")); // expect: 2
    println(good.unwrap_or(0));   // expect: 2
    println(bad.unwrap_or(-1));   // expect: -1
    check(true).unwrap();
    check(true).expect("must be ok");
    println(parse("1").unwrap() + parse("2").unwrap()); // expect: 3

    int? some = 5;
    println(some.unwrap());        // expect: 5
    println(some.expect("value")); // expect: 5
}
