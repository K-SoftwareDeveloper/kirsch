// Result の値を使わないと警告する（コンパイルは成功する）
Result<int, string> parse(string s) {
    return Ok(1);
}

Result<void, string> save() {
    return Ok();
}

Result<int, string> run() {
    parse("1");  // expect-warning: W0002
    save();      // expect-warning: W0002
    parse("2")?; // 使っている
    save()?;     // 使っている
    Result<int, string> r = parse("3");
    r = parse("4"); // 代入は使っている
    match (r) {
        Ok(_) => parse("5"), // expect-warning: W0002
        Err(_) => {}
    }
    return r;
}

void main() {
    match (run()) {
        Ok(v) => println(v), // expect: 1
        Err(e) => println(e),
    }
}
