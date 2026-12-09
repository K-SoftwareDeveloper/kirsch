// 引数の受け取り方: 値で受ける（所有権を受け取る）/ ref（借りて書き換える）/ const ref（借りて読む）
unique struct Handle {
    int fd;
    string name;
}

struct Vec {
    int x;
    int y;

    // 演算子オーバーロードの引数にも const ref を使える
    Vec operator+(const ref Vec o) const => Vec{x + o.x, y + o.y};
}

Handle open(int fd) => Handle{fd, "h{fd}"};

// 借りて読むだけ（所有権は移らない）
int fd_of(const ref Handle h) => h.fd;

string describe(const ref Handle h, int extra) => "{h.name}:{h.fd + extra}";

// 借りて書き換える
void bump(ref Handle h) {
    h.fd = h.fd + 1;
}

// 所有権を受け取る
void close(Handle h) {
    println("close {h.name}");
}

void main() {
    Handle h = open(1);
    println(fd_of(h));                          // expect: 1
    println(fd_of(h));                          // expect: 1
    bump(ref h);
    println(describe(h, fd_of(h)));             // expect: h1:4
    println(fd_of(open(7)));                    // expect: 7
    close(h);                                   // expect: close h1

    Vec a = Vec{1, 2};
    Vec b = a + a;
    println("{b.x} {b.y}");                     // expect: 2 4
}
