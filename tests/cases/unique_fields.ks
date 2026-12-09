// コピーできない値（unique struct）を、フィールドとリストの要素に持つ
unique struct File {
    int fd;

    ~File() {
        println("close {fd}");
    }
}

File open(int fd) => File{fd: fd};

// unique struct を値として持つ struct も unique struct にする
unique struct Pipe {
    File input;
    File output;
}

// class には、そのまま持たせられる
class Logger {
    File file;

    public Logger(File file) {
        this.file = file;
    }

    public int fd() const => file.fd;
}

int total(const ref List<File> files) {
    int sum = 0;
    for (int i in 0..files.len) {
        sum += files[i].fd;                     // 添字で読む（コピーしない）
    }
    return sum;
}

void main() {
    File a = open(1);
    List<File> files = [a, open(2)];            // a はリストに移る
    files.push(open(3));
    println(total(files));                      // expect: 6
    File last = files.pop();                    // pop で取り出す
    println("popped {last.fd}");                // expect: popped 3
    files[0] = open(4);                         // expect: close 1
    List<File> moved = files;                   // リストごと移す
    println(moved.len);                         // expect: 2

    Pipe p = Pipe{input: open(5), output: open(6)};
    println(p.input.fd + p.output.fd);          // expect: 11

    Logger log = Logger(open(7));
    println(log.fd());                          // expect: 7
    println("end");                             // expect: end
}                                               // expect: close 7
                                                // expect: close 6
                                                // expect: close 5
                                                // expect: close 4
                                                // expect: close 2
                                                // expect: close 3
