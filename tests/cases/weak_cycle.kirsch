// 循環参照: 親から子は強い参照、子から親は weak にすると、どちらも解放される
// （デバッグビルドでは、解放されずに残ったオブジェクトがあると終了時に報告される）
class Parent {
    public string name;
    public List<Child> children = [];
    public Parent(string n) { name = n; }
    ~Parent() { println("drop {name}"); }
};

class Child {
    public string name;
    public weak Parent? parent;
    public Child(string n) { name = n; }
    ~Child() { println("drop {name}"); }
};

void main() {
    Parent p = Parent("p");
    Child c = Child("c");
    c.parent = p;
    p.children.push(c);
    println(c.parent?.name ?? "none"); // expect: p
}
// expect: drop p
// expect: drop c
