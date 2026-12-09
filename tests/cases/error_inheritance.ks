class Base {
    public virtual int f() const => 1;
    public int g() const => 1;
};

class Derived : Base {
    public int f() const => 2; // expect-error: E0342
    public override int g() const => 2; // expect-error: E0342
};

struct Value : Base {}; // expect-error: E0341

class Needs {
    public Needs(int x) {}
};

class Child : Needs {
    public Child() {} // expect-error: E0338
};

void main() {
    Base b = Derived();
    Derived d = b; // expect-error: E0303
}
