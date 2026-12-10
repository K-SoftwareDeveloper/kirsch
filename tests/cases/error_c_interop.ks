// C のライブラリとの連携の誤り
import cpp "c_interop.h";

extern cpp {
    const i32 LIMIT;
    struct Pair {
        i32 a;
        i32 b;
    }
    void set_callback(extern fn(u32, i32) -> i32 cb);
}

void take(extern fn(string) f) {}           // expect-error: E0361

i32 handler(u32 mode, i32 value) => value;

void main() {
    i32 x = LIMIT();                        // expect-error: E0306
    set_callback((u32 m, i32 v) => v);      // expect-error: E0303
    i32[2] a = [1, 2, 3];                   // expect-error: E0303
    *const u8 p = null;
    string s = p.read_c_string();           // expect-error: E0359
    extern fn(u32, i32) -> i32 ok = handler;
    Pair q = Pair{c: 1};                    // expect-error: E0322
}
