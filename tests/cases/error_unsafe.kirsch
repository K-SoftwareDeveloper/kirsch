// unsafe と生ポインタの誤り
unsafe void danger() {}

i32 one() => 1;

void main() {
    i32 x = 1;
    *i32 p = &x;                            // expect-error: E0359
    i32 y = *p;                             // expect-error: E0359
    danger();                               // expect-error: E0359
    *i32 q = p + 1;                         // expect-error: E0359
    usize addr = cast<usize>(p);            // expect-error: E0359
    unsafe {
        *i32 r = &one();                    // expect-error: E0360
        i32 z = *x;                         // expect-error: E0360
        *void v = cast<*void>(r);
        i32 w = *v;                         // expect-error: E0360
        *void v2 = v + 1;                   // expect-error: E0360
        *const i32 c = r;
        *c = 3;                             // expect-error: E0309
        i64 bad = cast<i64>(1.5);           // expect-error: E0317
        *i32 back = c;                      // expect-error: E0303
    }
    fn() -> void g = danger;                // expect-error: E0315
    usize u = usize(p);                     // expect-error: E0317
    bool b = p < q;                         // expect-error: E0359
    i32? opt = null;
    bool e = opt == p;                      // expect-error: E0303
}
