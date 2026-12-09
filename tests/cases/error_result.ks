// Result の書き方・使い方の誤り
struct Loop { Result<Loop, int> next; } // expect-error: E0326

Result<int> one_arg() { // expect-error: E0302
    return Ok(1);
}

Result<int, void> void_err() { // expect-error: E0314
    return Ok(1);
}

void main() {
    auto a = Ok(1);                     // expect-error: E0335
    int b = Err("x");                   // expect-error: E0335
    Result<int, string> c = Ok("x");    // expect-error: E0303
    Result<void, string> d = Ok(1);     // expect-error: E0307
    Result<int, string> e = Ok();       // expect-error: E0307
    Result<int, string> f = Ok(value: 1); // expect-error: E0330

    Result<int, string> r = Ok(1);
    int g = match (r) { Ok(v) => v };   // expect-error: E0348
    int h = match (r) { Some(v) => v, _ => 0 }; // expect-error: E0322
    int i = match (r) { Ok => 1, _ => 0 };      // expect-error: E0347
    bool j = r == r;                    // expect-error: E0304
    println(r);                         // expect-error: E0304
}
