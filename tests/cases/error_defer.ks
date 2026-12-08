int main() {
    defer return 1;     // expect-error: E0336
    for (auto i in 0..3) {
        defer {
            break;      // expect-error: E0336
        }
        defer continue; // expect-error: E0336
    }
    defer int x = 1;    // expect-error: E0336
    int y;
    defer println(y);   // expect-error: E0310
    y = 1;
    return 0;
}
