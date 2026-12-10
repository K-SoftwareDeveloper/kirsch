// unsafe と生ポインタ（docs/spec.md §5.8）
struct Vec2 {
    f64 x;
    f64 y;
}

// unsafe 関数の本体は、全体が unsafe の中
unsafe void fill(*i32 buf, usize len, i32 value) {
    for (usize i = 0; i < len; i++) {
        *(buf + i) = value;
    }
}

// ポインタを受け取る・渡すのは unsafe の外でもよい
i32 sum(*const i32 p, usize n) {
    i32 total = 0;
    unsafe {
        *const i32 end = p + n;
        for (*const i32 q = p; q != end; q += 1) {
            total += *q;
        }
    }
    return total;
}

void main() {
    // null と比べるのは unsafe の外でもよい
    *i32 none = null;
    println(none == null);                  // expect: true

    i32 x = 10;
    unsafe {
        *i32 p = &x;
        *p = 20;
        println(x);                         // expect: 20
        *p += 1;
        println(*p);                        // expect: 21
        println(p != null);                 // expect: true
    }

    // フィールドのアドレス、`(*p).x`
    Vec2 v = Vec2{1.0, 2.0};
    unsafe {
        *Vec2 pv = &v;
        (*pv).x = 5.0;
        *f64 py = &v.y;
        *py = 7.5;
    }
    println(v.x);                           // expect: 5.0
    println(v.y);                           // expect: 7.5

    // cast: ポインタどうし、ポインタと整数
    i32 a = 0;
    unsafe {
        *i32 pa = &a;
        usize addr = cast<usize>(pa);
        println(cast<*i32>(addr) == pa);    // expect: true
        *void vp = cast<*void>(pa);
        *i32 again = cast<*i32>(vp);
        *again = 3;
    }
    println(a);                             // expect: 3

    // const の変数のアドレスは `*const T`（`*T` は `*const T` として使える）
    const i32 c = 5;
    unsafe {
        *const i32 pc = &c;
        println(*pc);                       // expect: 5
    }

    // 配列のように使う
    i32 n0 = 1;
    i32 total = 0;
    unsafe {
        fill(&n0, 1, 4);
        total = sum(&n0, 1);
    }
    println(total);                         // expect: 4

    // ポインタの差（要素の数）
    unsafe {
        *i32 p0 = &n0;
        *i32 end = p0 + 1;
        println(end - p0);                  // expect: 1
    }
}
