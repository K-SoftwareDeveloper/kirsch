int? maybe() => null;

void take(int x) {}

int main() {
    int? a = maybe();
    int b = a;          // expect-error: E0303
    take(a);            // expect-error: E0303
    auto n = null;      // expect-error: E0335
    if (a) {            // expect-error: E0303
    }
    int c = 1 ?? 2;     // expect-error: E0304
    bool d = a < 3;     // expect-error: E0304
    println(a);         // expect-error: E0304
    if (int x = 5) {    // expect-error: E0304
    }
    return 0;
}
