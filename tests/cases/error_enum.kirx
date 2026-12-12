// enum の書き方・使い方の誤り
enum Empty {} // expect-error: E0346

enum Color { Red, Green, Red } // expect-error: E0301

enum Shape { Circle(f64 radius), Rect(f64 w, f64 h) }

enum Bad { Nothing(void) } // expect-error: E0314

// struct は `T?` を通しても自分自身を値として含めない
struct Node { Node? next; } // expect-error: E0326

void main() {
    Color a = Color.Purple; // expect-error: E0322
    Color b = Color; // expect-error: E0321
    Color c = Color.Red(); // expect-error: E0307
    int x = Color.Red; // expect-error: E0303
    bool lt = Color.Red < Color.Green; // expect-error: E0304
    Color d = Color(1); // expect-error: E0306

    Shape s1 = Shape.Circle; // expect-error: E0307
    Shape s2 = Shape.Rect(1.0); // expect-error: E0307
    Shape s3 = Shape.Circle("1"); // expect-error: E0303
    Shape s4 = Shape.Circle(radius: 1.0); // expect-error: E0330
    bool eq = Shape.Circle(1.0) == Shape.Circle(1.0); // expect-error: E0304
    Map<Shape, int> m = []; // expect-error: E0345
}
