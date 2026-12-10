// C のライブラリとの連携（M12）: 定数、C の enum、C の構造体のリテラル、固定長の配列の
// フィールド、C の関数ポインタ（コールバック）
import cpp "c_interop.h";

extern cpp {
    const i32 LIMIT;                        // #define の値
    const string VERSION_NAME;
    const u32 MODE_A;                       // C の enum の値（enum は整数として扱う）
    const u32 MODE_B;

    struct Event {
        u32 mode;                           // C では enum Mode
        f32[2] pos;                         // C の配列
        *const u8 name;
        extern fn(i32) on;                  // C の関数ポインタ
    }

    struct Pair {
        i32 a;
        i32 b;
    }

    void set_callback(extern fn(u32, i32) -> i32 cb);
    i32 fire(i32 value);
    f32 event_sum(*const Event e);
    void call_on(*const Event e);
    i32 pair_sum(Pair p);
}

// コールバックにするトップレベルの関数（キャプチャがない）
i32 handler(u32 mode, i32 value) => i32(mode) * 100 + value;

void on_event(i32 n) {
    println(n);
}

void main() {
    println(LIMIT);                         // expect: 100
    println(VERSION_NAME);                  // expect: v1

    println(fire(1));                       // expect: -1
    set_callback(handler);
    println(fire(5));                       // expect: 205

    // C の構造体はフィールドの名前で作る（書かなかったフィールドは 0）
    List<u8> name = "click".c_bytes();
    Event e = Event{mode: MODE_A, pos: [1.5, 2.0], on: on_event};
    println(e.mode);                        // expect: 1
    e.pos[1] = 3.0;
    unsafe {
        e.name = name.as_ptr();
        println(e.name.read_c_string());    // expect: click
        println(event_sum(&e));             // expect: 5.5
        call_on(&e);                        // expect: 7
    }
    println(pair_sum(Pair{b: 2, a: 40}));   // expect: 42
    Pair zero = Pair{};
    println(zero.a + zero.b);               // expect: 0

    extern fn(i32) none = null;
    println(none == null);                  // expect: true
}
