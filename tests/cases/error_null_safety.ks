// 参照型の変数は null にならない
class Node {
    public int value = 0;
};

void main() {
    Node a = null; // expect-error: E0335
    Node? b = Node();
    Node c = b; // expect-error: E0303
    int v = a.value;
    int w = b.value; // expect-error: E0322
    int x = c?.value ?? 0; // expect-error: E0304
}
