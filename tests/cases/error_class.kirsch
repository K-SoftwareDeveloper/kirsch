// class のアクセス修飾子とフィールドの初期化の検査
class Handle {
    int fd;
    public Handle(int fd) {
        this.fd = fd;
    }
};

class Owner {
    Handle h;
    public Owner(bool open) {
        if (open) {
            h = Handle(3);
        }
    } // expect-error: E0339
};

void main() {
    Handle h = Handle(1);
    println(h.fd); // expect-error: E0337
    Handle bad = Handle{fd: 2}; // expect-error: E0324
}
