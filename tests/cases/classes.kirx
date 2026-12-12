// class: 参照型。代入するとオブジェクトを共有し、最後の参照が消えた瞬間にデストラクタが走る
class Node {
    public int value;
    public Node? next;
};

class Account {
    private string owner;
    private int balance = 0;
    public static int opened = 0;

    public Account(string owner) {
        this.owner = owner;
        opened += 1;
        println("open {owner}");
    }

    public Account(string owner, int initial) {
        this.owner = owner;
        balance = initial;
        opened += 1;
        println("open {owner} with {initial}");
    }

    public ~Account() {
        println("close {owner} ({balance})");
    }

    public void deposit(int amount) {
        balance += amount;
    }

    public int get() const => balance;

    public Account me() => this;
};

// 引数の class のオブジェクトは、読み取り専用の引数でも中身を書き換えられる
void pay(Account a, int amount) {
    a.deposit(amount);
}

int length(Node head) {
    int n = 1;
    Node cur = head;
    while (true) {
        if (Node next = cur.next) {
            cur = next;
            n += 1;
        } else {
            return n;
        }
    }
}

void main() {
    // 暗黙のコンストラクタ（フィールドを順に受け取る。`T?` は省略すると null）
    Node a = Node(1);
    Node b = a;
    b.value = 5;
    println(a.value); // expect: 5
    Node list = Node(3, Node(2, Node(value: 1)));
    println(length(list)); // expect: 3

    {
        Account x = Account("alice"); // expect: open alice
        pay(x, 10);
        const Account same = x.me();
        same.deposit(5);
        println(x.get()); // expect: 15
    } // expect: close alice (15)

    Account y = Account("bob", 100); // expect: open bob with 100
    Account z = y;
    y = Account("carol"); // expect: open carol
    println(z.get()); // expect: 100
    z = y; // expect: close bob (100)
    println(Account.opened); // expect: 3
    println("end"); // expect: end
} // expect: close carol (0)
