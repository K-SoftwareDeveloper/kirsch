struct Counter {
    int n = 0;
    int get() const { return n; }
    void inc() { n += 1; }
};

void main() {
    const Counter c = Counter{};
    c.inc(); // expect-error: E0309
}
