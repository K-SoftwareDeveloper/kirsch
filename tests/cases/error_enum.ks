// enum の書き方・使い方の誤り
enum Empty {} // expect-error: E0346

enum Color { Red, Green, Red } // expect-error: E0301

void main() {
    Color a = Color.Purple; // expect-error: E0322
    Color b = Color; // expect-error: E0321
    Color c = Color.Red(); // expect-error: E0307
    int x = Color.Red; // expect-error: E0303
    bool lt = Color.Red < Color.Green; // expect-error: E0304
    Color d = Color(1); // expect-error: E0306
}
