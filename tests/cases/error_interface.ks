// interface の書き方と使い方の誤り
interface Shape {
    double area() const;
};

interface Bad {
    int x;                          // expect-error: E0343
    int body() const => 1;
};

interface Child : Shape {
};

class Missing : Shape {             // expect-error: E0344
};

class Hidden : Shape {
    private double area() const => 1.0;
};

class Twice : Shape, Shape {        // expect-error: E0341
    public double area() const => 1.0;
};

int main() {
    Shape s = Shape();
    Shape t = Shape{};              // expect-error: E0324
    return 0;
}
