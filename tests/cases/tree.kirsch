// M3 のサンプル: 木構造。子は強い参照（List<Node>）で、親は weak で持つ
// 親子が強い参照で互いを指すと循環して壊れなくなるので、親への参照は weak にする

class Node {
    // 生きているノードの数
    public static int alive = 0;

    public string name;
    private weak Node? parent;
    private List<Node> children = [];

    public Node(string name) {
        this.name = name;
        alive += 1;
    }

    public ~Node() {
        alive -= 1;
    }

    // 子を作って加え、その子を返す
    public Node add(string child_name) {
        Node child = Node(child_name);
        child.parent = this;
        children.push(child);
        return child;
    }

    // 根からこのノードまでの道のり
    public string path() const {
        if (Node p = parent) {
            return "{p.path()}/{name}";
        }
        return name;
    }

    public int depth() const {
        if (Node p = parent) {
            return p.depth() + 1;
        }
        return 0;
    }

    // このノードを根とする部分木のノードの数
    public int count() const {
        int n = 1;
        for (Node c in children) {
            n += c.count();
        }
        return n;
    }

    // 字下げして木を表示する
    public void print_tree() const {
        string indent = "";
        for (int i in 0..depth()) {
            indent += "  ";
        }
        println("{indent}{name}");
        for (Node c in children) {
            c.print_tree();
        }
    }

    public bool has_parent() const => parent != null;
};

void main() {
    Node? leaf = null;
    {
        Node root = Node("root");
        Node usr = root.add("usr");
        Node bin = usr.add("bin");
        usr.add("lib");
        root.add("etc").add("hosts");
        leaf = bin.add("kirsch");

        root.print_tree();
        // expect: root
        // expect:   usr
        // expect:     bin
        // expect:       kirsch
        // expect:     lib
        // expect:   etc
        // expect:     hosts
        println(root.count()); // expect: 7
        println(Node.alive);   // expect: 7
        if (Node l = leaf) {
            println(l.path());  // expect: root/usr/bin/kirsch
            println(l.depth()); // expect: 3
        }
    }
    // root の変数がなくなると、木のノードはすべて壊れる。leaf はまだ指しているので残る
    println(Node.alive); // expect: 1
    if (Node l = leaf) {
        // 親はもう壊れたので、weak の参照は null になっている
        println(l.has_parent()); // expect: false
        println(l.path());       // expect: kirsch
    }
    leaf = null;
    println(Node.alive); // expect: 0
}
