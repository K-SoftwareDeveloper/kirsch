// unique struct: コピーできない値型。代入・引数・return で所有権が移る
unique struct Handle {
    int fd;
    string name;

    void show() const {
        println("{name}: {fd}");
    }
}

Handle open(int fd) => Handle{fd, "h{fd}"};

// 値で受ける引数は所有権を受け取る
void close(Handle h) {
    println("close {h.fd}");
}

Handle rename(Handle h, string name) => Handle{h.fd, name};

void main() {
    Handle h = open(3);
    h.show();                                   // expect: h3: 3
    Handle g = h;                               // 所有権が g に移る
    g.show();                                   // expect: h3: 3
    close(g);                                   // expect: close 3

    // 一時的な値はそのまま渡せる
    Handle k = rename(open(4), "log");
    k = rename(k, "log2");                      // 移して、入れ直す
    k.show();                                   // expect: log2: 4

    // どちらの枝でも移す
    Handle j = open(5);
    if (j.fd > 4) {
        close(j);                               // expect: close 5
    } else {
        j.show();
    }
    j = open(6);                                // 移した変数には入れ直せる
    j.show();                                   // expect: h6: 6

    // ループの中で移しても、次の周回までに入れ直せばよい
    Handle cur = open(10);
    for (int i = 0; i < 2; i++) {
        close(cur);
        cur = open(11 + i);
    }
    // expect: close 10
    // expect: close 11
    cur.show();                                 // expect: h12: 12
}
