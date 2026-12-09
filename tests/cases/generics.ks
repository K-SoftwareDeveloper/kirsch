// ジェネリックな関数・struct・class（単相化して C++ のテンプレートにする）
T pick<T>(bool c, T a, T b) {
    if (c) {
        return a;
    }
    return b;
}

T last<T>(List<T> xs) {
    T result = xs[0];
    for (auto x in xs) {
        result = x;
    }
    return result;
}

List<T> twice<T>(T x) => [x, x];

struct Pair<A, B> {
    A first;
    B second;

    Pair<B, A> swap() const => Pair<B, A>{second, first};
    // メソッド自身の型引数
    Pair<A, C> with_second<C>(C c) const => Pair{first, c};
};

class Node<T> {
    public T value;
    public Node<T>? next;
    public Node(T value) { this.value = value; }
};

class Stack<T> {
    Node<T>? head;
    int count = 0;

    public void push(T v) {
        Node<T> n = Node(v);
        n.next = head;
        head = n;
        count += 1;
    }

    public T? pop() {
        if (Node<T> h = head) {
            head = h.next;
            count -= 1;
            return h.value;
        }
        return null;
    }

    public int size() const => count;
};

struct Vec2 {
    float x = 0.0;
    float y = 0.0;
};

// 型引数の値（Vec2）を値として含む
struct Holder {
    Pair<Vec2, int> p;
};

// 自分自身をジェネリックな struct を通して含む enum のケースは箱に入れる
enum Tree {
    Leaf(int v),
    Branch(Pair<Tree, Tree> children),
};

int sum(Tree t) => match (t) {
    Leaf(v) => v,
    Branch(p) => sum(p.first) + sum(p.second),
};

void main() {
    // 型引数は引数から決まる。リテラルは置かれた場所の型に合わせる
    println(pick(true, "a", "b"));  // expect: a
    i64 big = pick(false, 1, 2);
    println(big);                   // expect: 2
    println(pick<f64>(true, 1, 2)); // expect: 1.0
    println(last([1, 2, 3]));       // expect: 3
    println(last(twice('x')));      // expect: x

    auto p = Pair{first: 1, second: "one"};
    auto q = p.swap();
    println(q.first);               // expect: one
    println(q.second);              // expect: 1
    println(p.with_second(2.5).second); // expect: 2.5

    // 型引数は書いてもよく、置かれた場所の型からも決まる
    auto s = Stack<string>();
    Stack<List<int>> lists = Stack();
    s.push("x");
    s.push("y");
    lists.push([1, 2]);
    println(s.size());              // expect: 2
    println(s.pop() ?? "none");     // expect: y
    println(s.pop() ?? "none");     // expect: x
    println(s.pop() ?? "none");     // expect: none
    println(lists.size());          // expect: 1

    Holder h = Holder{Pair<Vec2, int>{Vec2{x: 1.5}, 3}};
    println(h.p.first.x);           // expect: 1.5
    List<Pair<int, char>> pairs = [Pair{1, 'a'}, Pair{2, 'b'}];
    println(pairs[1].second);       // expect: b

    Tree t = Tree.Branch(Pair{Tree.Leaf(1), Tree.Branch(Pair{Tree.Leaf(2), Tree.Leaf(3)})});
    println(sum(t));                // expect: 6
}
