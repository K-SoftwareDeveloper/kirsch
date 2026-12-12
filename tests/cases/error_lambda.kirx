// ラムダ・関数型の誤り
int apply(fn(int) -> int f, int x) => f(x);
int twice(int x) => x * 2;
int twice(string s) => 0;
U id<U>(U x) => x;
struct S {
    fn(int) -> int f = (x) => x;          // expect-error: E0353
    int m() => 1;
};
void bad(fn(int, void) f) {}              // expect-error: E0314

void main() {
    auto a = (x) => x;                     // expect-error: E0335
    auto b = apply((x, y) => x, 1);        // expect-error: E0353
    auto c = apply((x) => "s", 1);         // expect-error: E0303
    fn(int) -> int f = (x) => x;
    f(1, 2);                               // expect-error: E0307
    auto g = twice;                        // expect-error: E0315
    auto h = id;                           // expect-error: E0315
    auto j = () {
        if (true) {
            return 1;
        }
    };                                     // expect-error: E0311
    auto k = () => {
        return;
        return 1;                          // expect-error: E0312
    };
    bool same = f == f;                    // expect-error: E0304
    auto o = (int x) {
        break;                             // expect-error: E0313
    };
    int q = 5;
    q(1);                                  // expect-error: E0306
}
