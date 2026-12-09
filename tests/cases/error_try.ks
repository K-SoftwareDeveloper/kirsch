// `?` の使い方の誤り
Result<int, string> parse(string s) {
    return Ok(1);
}

Result<int, int> other_error() {
    return Ok(parse("1")?); // expect-error: E0350
}

int not_result() {
    return parse("1")?; // expect-error: E0350
}

int not_optional(int? x) {
    return x?; // expect-error: E0350
}

Result<int, string> not_result_operand(int x) {
    return Ok(x?); // expect-error: E0304
}

void f(int x = parse("1")?) {} // expect-error: E0350

Result<int, string> in_defer() {
    defer parse("1")?; // expect-error: E0350
    return Ok(1);
}

void main() {
    parse("1")?; // expect-error: E0350
}
