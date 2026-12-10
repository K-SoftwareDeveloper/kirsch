// `[ref x]` と escaping の誤り
void for_each(List<int> xs, fn(int) f) {}
void later(escaping fn(int) f) {}
struct S {
    fn(int) f;
};

fn(int) keep(fn(int) f) => f;                   // expect-error: E0355
void store(fn(int) f) {
    auto g = f;                                 // expect-error: E0355
    later(f);                                   // expect-error: E0355
    later((x) => f(x));                         // expect-error: E0355
    for_each([], (x) => f(x));
    S s = S{f};                                 // expect-error: E0355
}
void bad(escaping int x) {}                     // expect-error: E0355

void main() {
    int total = 0;
    auto a = [ref total](int x) { total += x; }; // expect-error: E0355
    later([ref total](x) { total += x; });      // expect-error: E0355
    for_each([], [ref nope](x) {});             // expect-error: E0354
    for_each([], [ref total, ref total](x) {}); // expect-error: E0354
    for_each([], [ref for_each](x) {});         // expect-error: E0354
    auto outer = () {
        for_each([], [ref total](x) {});        // expect-error: E0354
    };
    fn(fn(int)) call = (g) => g(1);
    call([ref total](x) {});                    // expect-error: E0355
    for_each([], (x) { total += x; });          // expect-error: E0309
}
