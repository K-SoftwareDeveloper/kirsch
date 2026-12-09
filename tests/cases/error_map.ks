// 辞書と集合の誤り
int main() {
    const Map<string, int> m = ["a": 1];
    m["b"] = 2;                       // expect-error: E0309
    Map<double, int> bad = [];        // expect-error: E0345
    Set<int> s = [1];
    int y = s[0];                     // expect-error: E0304
    Map<string, int> lit = [1, 2];    // expect-error: E0303
    return 0;
}
