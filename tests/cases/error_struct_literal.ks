struct P {
    int x;
    int y = 0;
};

void main() {
    P p = P{y: 1}; // expect-error: E0324
}
