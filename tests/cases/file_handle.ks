// サンプル: ファイルハンドルを unique struct で包んで扱う（RAII）
//
// 本物のファイルの代わりに、メモリの上の小さなファイルシステム（class）を使う。
// File は開いたファイルの番号（fd）を持つ unique struct で、コピーできない。
// 所有権を移していない File は、スコープの終わりで必ずデストラクタが閉じる。

class FileSystem {
    Map<string, string> contents = [];
    Map<int, string> open_paths = [];
    int next_fd = 3;

    public int open(string path) {
        int fd = next_fd;
        next_fd++;
        open_paths[fd] = path;
        if (!contents.contains(path)) {
            contents[path] = "";
        }
        return fd;
    }

    public void write(int fd, string text) {
        string path = open_paths.get(fd) ?? "";
        contents[path] = (contents.get(path) ?? "") + text;
    }

    public string read(string path) const => contents.get(path) ?? "";

    public void close(int fd) {
        open_paths.remove(fd);
    }

    public int open_count() const => open_paths.len;
}

unique struct File {
    FileSystem fs;
    int fd;
    string path;

    ~File() {
        fs.close(fd);
        println("  close {path} (fd {fd})");
    }

    void write(string text) const {
        fs.write(fd, text);
    }

    void write_line(string text) const {
        write(text + "\n");
    }
}

File open(FileSystem fs, string path) {
    File f = File{fs: fs, fd: fs.open(path), path: path};
    println("  open {path} (fd {f.fd})");
    return f;                                   // 所有権を呼び出し元へ移す（ここでは閉じない）
}

// 借りて書くだけ（所有権は移らない）
void write_header(const ref File f, string title) {
    f.write_line("# {title}");
}

// 所有権を受け取る: 関数の終わりで閉じる
void finish(File f, int lines) {
    f.write_line("({lines} lines)");
}

// 書き込み先を ref で受け取り、別のファイルに差し替える（古いファイルは閉じる）
void rotate(ref File f, FileSystem fs, string path) {
    f = open(fs, path);
}

int count_lines(string text) {
    int n = 0;
    for (char c in text.chars()) {
        if (c == '\n') {
            n++;
        }
    }
    return n;
}

// 中身を 1 行ずつ表示する
void show(string text) {
    for (string line in text.split("\n")) {
        if (line.len > 0) {
            println("  | {line}");
        }
    }
}

void main() {
    FileSystem fs = FileSystem();

    println("1. スコープの終わりで閉じる");      // expect: 1. スコープの終わりで閉じる
    if (true) {
        File log = open(fs, "log.txt");         // expect:   open log.txt (fd 3)
        log.write_line("start");
        println("  open files: {fs.open_count()}"); // expect:   open files: 1
    }                                           // expect:   close log.txt (fd 3)
    println("  open files: {fs.open_count()}"); // expect:   open files: 0

    println("2. 所有権を移す");                  // expect: 2. 所有権を移す
    File report = open(fs, "report.md");        // expect:   open report.md (fd 4)
    write_header(report, "Report");             // 借りるだけ
    report.write_line("all good");
    File moved = report;                        // report の所有権は moved に移る（閉じない）
    finish(moved, 2);                           // expect:   close report.md (fd 4)
    show(fs.read("report.md"));                 // expect:   | # Report
                                                // expect:   | all good
                                                // expect:   | (2 lines)

    println("3. ref で差し替える");               // expect: 3. ref で差し替える
    File out = open(fs, "a.txt");               // expect:   open a.txt (fd 5)
    out.write("in a");
    rotate(ref out, fs, "b.txt");               // expect:   open b.txt (fd 6)
                                                // expect:   close a.txt (fd 5)
    out.write("in b");
    println("  {out.path}: {fs.read(out.path)}"); // expect:   b.txt: in b

    println("4. リストで複数のファイルを持つ");   // expect: 4. リストで複数のファイルを持つ
    List<File> parts = [];
    for (int i in 1..4) {
        parts.push(open(fs, "part{i}.txt"));    // expect:   open part1.txt (fd 7)
                                                // expect:   open part2.txt (fd 8)
                                                // expect:   open part3.txt (fd 9)
    }
    for (int i in 0..parts.len) {
        parts[i].write_line("part {i + 1}");
    }
    File last = parts.pop();                    // 取り出すと、所有権が last に移る
    println("  open files: {fs.open_count()}"); // expect:   open files: 4
    parts.clear();                              // expect:   close part1.txt (fd 7)
                                                // expect:   close part2.txt (fd 8)
    println("  open files: {fs.open_count()}"); // expect:   open files: 2

    println("5. ラムダに持たせる");              // expect: 5. ラムダに持たせる
    File notes = open(fs, "notes.txt");         // expect:   open notes.txt (fd 10)
    fn(string) -> void note = (string s) => notes.write_line(s);
    note("first");
    note("second");
    println("  lines: {count_lines(fs.read("notes.txt"))}"); // expect:   lines: 2
    println("end");                             // expect: end
}                                               // expect:   close notes.txt (fd 10)
                                                // expect:   close part3.txt (fd 9)
                                                // expect:   close b.txt (fd 6)
