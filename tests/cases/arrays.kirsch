// 固定長の配列 `T[N]`（値型）
struct Color {
    f32[4] rgba;
}

f32 sum(f32[4] xs) {
    f32 total = 0.0;
    for (auto x in xs) {
        total += x;
    }
    return total;
}

void main() {
    f32[4] a = [1.0, 2.0, 3.0, 4.0];
    a[1] = 5.0;
    println(a[1]);                          // expect: 5.0
    println(a.len);                         // expect: 4
    println(sum(a));                        // expect: 13.0

    // `[]` ならすべて 0
    i32[3] zeros = [];
    println(zeros[2]);                      // expect: 0

    // 値型なので、コピーは別の値
    Color c = Color{a};
    c.rgba[0] = 9.0;
    println(c.rgba[0]);                     // expect: 9.0
    println(a[0]);                          // expect: 1.0

    // 配列の配列
    i32[2][3] grid = [];
    grid[2][1] = 7;
    println(grid[2][1]);                    // expect: 7

    // 要素の並びを指すポインタ（unsafe）
    unsafe {
        *i32 p = zeros.as_mut_ptr();
        *(p + 1) = 4;
    }
    println(zeros[1]);                      // expect: 4
}
