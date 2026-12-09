// 継承（単一）と virtual / override。メソッドはデフォルトで非仮想
class Animal {
    protected string name;

    public Animal(string name) {
        this.name = name;
    }

    public virtual string sound() const => "...";

    // 非仮想のメソッドから virtual のメソッドを呼ぶと、実際の class のものが呼ばれる
    public string speak() const => "{name}: {sound()}";

    public ~Animal() {
        println("~Animal {name}");
    }
};

class Dog : Animal {
    private int tricks = 0;

    public Dog(string name) {
        super(name);
    }

    public override string sound() const => "woof";

    public void learn() {
        tricks += 1;
    }

    public int trick_count() const => tricks;

    public ~Dog() {
        println("~Dog {name}");
    }
};

class Puppy : Dog {
    public Puppy(string name) {
        super(name + " jr.");
    }

    public override string sound() const => "yip";
};

// 基底 class が暗黙のコンストラクタなら、super(...) でフィールドに値を渡す
class Point {
    public int x;
    public int y = 0;
};

class Labeled : Point {
    public string label;

    public Labeled(string label, int x) {
        super(x);
        this.label = label;
    }
};

void introduce(Animal a) {
    println(a.speak());
}

void main() {
    Dog rex = Dog("rex");
    rex.learn();
    List<Animal> zoo = [Animal("cat"), rex, Puppy("pochi")];
    for (auto a in zoo) {
        introduce(a);
    }
    // expect: cat: ...
    // expect: rex: woof
    // expect: pochi jr.: yip
    println(rex.trick_count()); // expect: 1

    Animal? maybe = rex;
    println(maybe?.sound() ?? "none"); // expect: woof

    Labeled p = Labeled("origin", 3);
    println("{p.label} {p.x} {p.y}"); // expect: origin 3 0

    zoo.clear();
    // expect: ~Animal cat
    // expect: ~Dog pochi jr.
    // expect: ~Animal pochi jr.
    println("end"); // expect: end
}
// expect: ~Dog rex
// expect: ~Animal rex
