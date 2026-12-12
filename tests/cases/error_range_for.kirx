int main() {
    for (int i in 0..3) {
        i = 5; // expect-error: E0309
    }
    for (auto c in 'a'..'z') { // expect-error: E0304
    }
    for (int x in 42) { // expect-error: E0304
    }
    auto missing; // expect-error: E0335
    return 0;
}
