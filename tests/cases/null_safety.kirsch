// null 安全: 参照型は null にならない。null を許すときは `T?` と書き、`?.` `??` `if (T x = opt)` で使う
class File {
    public string path;
    private List<string> lines = [];

    public void write(string s) {
        lines.push(s);
    }

    public int count() const => lines.len;

    public void close() {
        println("close {path} ({lines.len} lines)");
    }
};

class User {
    public string name;
    public User? friend;
};

File? open(string path) {
    if (path == "") {
        return null;
    }
    return File(path);
}

void main() {
    File? f = open("out.txt");
    File? missing = open("");

    f?.write("hello");
    missing?.write("never");
    println(f?.count() ?? -1);       // expect: 1
    println(missing?.count() ?? -1); // expect: -1

    if (File file = f) {
        file.write("hi");
        file.close(); // expect: close out.txt (2 lines)
    }
    missing?.close();

    User alice = User("alice");
    User? bob = User("bob", alice);
    User? nobody = null;
    println(bob?.name ?? "anonymous");    // expect: bob
    println(nobody?.name ?? "anonymous"); // expect: anonymous
    // `?.` は 1 段ずつ書く（途中の値も `T?`）
    println(bob?.friend?.name ?? "none");  // expect: alice
    println(alice.friend?.name ?? "none"); // expect: none

    string? text = "kirsch";
    println(text?.len ?? 0); // expect: 6
}
