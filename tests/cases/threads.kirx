// 並行処理（docs/spec.md §14）: shared class、Mutex / Atomic / Channel、thread.scope / spawn / join
import std.thread;

// 別のスレッドと共有するオブジェクト。フィールドは const か、スレッドの間で安全な型
shared class Stats {
    public const string name;
    Mutex<Map<string, int>> counts = Mutex<Map<string, int>>([]);
    public Atomic<i64> total = Atomic<i64>(0);

    public Stats(string n) {
        name = n;
    }

    public void add(string key) {
        counts.update((Map<string, int> m) {
            Map<string, int> next = m;
            next[key] = (m.get(key) ?? 0) + 1;
            return next;
        });
        i64 before = total.fetch_add(1);
    }

    public int count(string key) const => counts.get().get(key) ?? 0;
}

i64 sum(List<i64> xs) => xs.reduce(0, (i64 acc, i64 x) => acc + x);

void main() {
    List<i64> first = [];
    List<i64> second = [];
    for (i64 i = 1; i <= 1000; i++) {
        if (i <= 500) {
            first.push(i);
        } else {
            second.push(i);
        }
    }

    // spawn したスレッドの結果を join で受け取る。スコープを抜けるときにすべて終わっている
    i64 total = thread.scope((s) {
        auto h1 = s.spawn(() => sum(first));
        thread.Handle<i64> h2 = s.spawn(() => sum(second));
        return h1.join() + h2.join();
    });
    println(total);                         // expect: 500500

    // shared class のオブジェクトを、いくつものスレッドから使う
    Stats stats = Stats("words");
    thread.scope((thread.Scope s) {
        for (int t = 0; t < 4; t++) {
            s.spawn(() {
                for (int i = 0; i < 100; i++) {
                    if (i % 2 == 0) {
                        stats.add("even");
                    } else {
                        stats.add("odd");
                    }
                }
            });
        }
    });
    println(stats.count("even"));           // expect: 200
    println(stats.total.load());            // expect: 400
    println(stats.name);                    // expect: words

    // Channel でスレッドどうしで値を受け渡す
    Channel<int> ch = Channel<int>();
    thread.scope((s) {
        s.spawn(() {
            for (int i = 1; i <= 3; i++) {
                ch.send(i * 10);
            }
            ch.close();
        });
        for (int i = 0; i < 4; i++) {
            if (int v = ch.receive()) {
                println(v);
            } else {
                println("closed");
            }
        }
    });
    // expect: 10
    // expect: 20
    // expect: 30
    // expect: closed

    // void のスレッドも join できる
    Atomic<int> done = Atomic(0);
    thread.scope((s) {
        auto h = s.spawn(() { done.store(1); });
        h.join();
        println(done.load());               // expect: 1
    });

    // Mutex / Atomic（型引数は置かれた場所の型か、引数の型から決まる）
    Mutex<int> m = Mutex(5);
    m.set(6);
    println(m.get());                       // expect: 6
    Atomic<u64> a = Atomic<u64>(10);
    println(a.exchange(20));                // expect: 10
    println(a.compare_exchange(20, 30));    // expect: true
    println(a.compare_exchange(20, 40));    // expect: false
    println(a.fetch_sub(5));                // expect: 30
    println(a.load());                      // expect: 25
    Atomic<bool> flag = Atomic(false);
    flag.store(true);
    println(flag.load());                   // expect: true
}
