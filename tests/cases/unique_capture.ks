// unique struct の値をラムダにキャプチャすると、所有権がラムダに移る
unique struct File {
    int fd;

    ~File() {
        println("close {fd}");
    }

    int size() const => fd * 100;
}

File open(int fd) => File{fd: fd};

// 引数で受け取った値を、返すラムダに持たせる
fn() -> int sizer(File f) {
    return () => f.size() + f.fd;
}

void main() {
    File a = open(1);
    fn() -> int read = () => a.size();          // a の所有権はラムダに移る
    println(read());                            // expect: 100
    fn() -> int again = read;                   // ラムダのコピーは同じ値を共有する
    println(again());                           // expect: 100

    fn() -> int s = sizer(open(2));
    println(s());                               // expect: 202

    File b = open(3);
    List<int> xs = [1, 2];
    // map に渡したラムダが b を持ち、文の終わりでラムダと一緒に壊れる
    List<int> ys = xs.map((int x) => x + b.fd); // expect: close 3
    println(ys[1]);                             // expect: 5
    println("end");                             // expect: end
}                                               // expect: close 2
                                                // expect: close 1
