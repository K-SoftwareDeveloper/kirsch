// unique struct のデストラクタ: 所有権を移していない値でだけ呼ぶ
unique struct File {
    int fd;
    string name = "file";

    ~File() {
        println("close {fd}");
    }
}

File open(int fd) {
    println("open {fd}");
    return File{fd: fd};
}

// 値で受けた引数は、関数の終わりで閉じる（ほかへ移さなければ）
void use(File f) {
    println("use {f.fd}");
}

File pass(File f) => f;                         // 移して返すので、ここでは閉じない

unique struct Guard<T> {
    T value;

    ~Guard() {
        defer println("guard done");
        println("guard drop");
    }
}

void branch(bool give) {
    File f = open(10);
    if (give) {
        use(f);
    }
    println("branch end");                      // 移していなければ、ここで閉じる
}

void main() {
    File a = open(1);                           // expect: open 1
    File b = a;                                 // 移すだけ（閉じない）
    use(open(2));                               // expect: open 2
                                                // expect: use 2
                                                // expect: close 2
    open(3);                                    // expect: open 3
                                                // expect: close 3
    File c = open(4);                           // expect: open 4
    c = open(5);                                // expect: open 5
                                                // expect: close 4
    File d = pass(pass(open(6)));               // expect: open 6
    branch(true);                               // expect: open 10
                                                // expect: use 10
                                                // expect: close 10
                                                // expect: branch end
    branch(false);                              // expect: open 10
                                                // expect: branch end
                                                // expect: close 10
    for (int i = 0; i < 2; i++) {
        File t = open(20 + i);                  // expect: open 20
                                                // expect: close 20
                                                // expect: open 21
                                                // expect: close 21
    }
    Guard<int> g = Guard<int>{value: 1};
    println("end");                             // expect: end
}                                               // expect: guard drop
                                                // expect: guard done
                                                // expect: close 6
                                                // expect: close 5
                                                // expect: close 1
