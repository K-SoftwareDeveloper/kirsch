// unique struct の所有権の誤り
unique struct Handle {
    int fd;

    Handle copy() const => this;                // expect-error: E0357
}

void take(Handle h) {}
void two(int fd, Handle h) {}
void edit(ref Handle h) {
    Handle g = h;                               // expect-error: E0357
}
struct Holder {
    Handle h;                                   // expect-error: E0357
}

void look(const ref Handle h) {
    take(h);                                    // expect-error: E0357
    h.fd = 2;                                   // expect-error: E0309
}

void main() {
    Handle h = Handle{1};
    Handle g = h;
    println(h.fd);                              // expect-error: E0356

    Handle a = Handle{2};
    for (int i = 0; i < 3; i++) {
        take(a);                                // expect-error: E0356
    }

    Handle b = Handle{3};
    if (b.fd > 0) {
        take(b);
    }
    take(b);                                    // expect-error: E0356

    Handle c = Handle{4};
    two(c.fd, c);                               // expect-error: E0356

    const Handle d = Handle{5};
    take(d);                                    // expect-error: E0357

    List<Handle> hs = [Handle{5}];
    for (Handle x in hs) {}                     // expect-error: E0357
    Handle first = hs[0];                       // expect-error: E0357

    Handle e = Handle{6};
    fn() -> int f = () => e.fd;
    println(e.fd);                              // expect-error: E0356
    fn() -> void t = () => take(f2());
}

Handle f2() => Handle{7};

void nested(Handle h) {
    fn() -> fn() -> int f = () => () => h.fd;   // expect-error: E0357
}
