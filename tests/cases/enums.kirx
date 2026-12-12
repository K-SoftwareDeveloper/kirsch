// 値を持たないケースだけの enum: ケースの値、比較、フィールド・引数・リスト・辞書のキー
enum Color { Red, Green, Blue }

enum Direction {
    North,
    East,
    South,
    West,
};

struct Pixel {
    int x;
    Color color = Color.Red;
};

Direction turn_right(Direction d) {
    if (d == Direction.North) {
        return Direction.East;
    }
    if (d == Direction.East) {
        return Direction.South;
    }
    if (d == Direction.South) {
        return Direction.West;
    }
    return Direction.North;
}

string color_name(Color c) {
    if (c == Color.Red) {
        return "red";
    }
    if (c == Color.Green) {
        return "green";
    }
    return "blue";
}

void main() {
    Color c = Color.Green;
    println(color_name(c)); // expect: green
    c = Color.Blue;
    println(color_name(c)); // expect: blue
    println(c == Color.Blue); // expect: true
    println(c != Color.Red); // expect: true

    auto d = Direction.North;
    for (int i = 0; i < 5; i++) {
        d = turn_right(d);
    }
    println(d == Direction.East); // expect: true

    Pixel p = Pixel{x: 3};
    println(color_name(p.color)); // expect: red
    p.color = Color.Green;
    println(color_name(p.color)); // expect: green

    List<Color> colors = [Color.Red, Color.Blue, Color.Blue];
    println(colors.contains(Color.Blue)); // expect: true
    println(colors.contains(Color.Green)); // expect: false

    Map<Color, int> counts = [];
    for (auto col in colors) {
        counts[col] = (counts.get(col) ?? 0) + 1;
    }
    for (auto (col, n) in counts) {
        println("{color_name(col)}: {n}");
    }
    // expect: red: 1
    // expect: blue: 2

    Set<Direction> seen = [Direction.West, Direction.North, Direction.West];
    println(seen.len); // expect: 2
}
