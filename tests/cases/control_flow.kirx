// if / while / for / break / continue
void main() {
    int sum = 0;
    for (int i = 0; i < 10; i++) {
        if (i % 2 == 0) {
            continue;
        }
        if (i > 7) {
            break;
        }
        sum += i;
    }
    println(sum); // expect: 16

    int n = 0;
    while (true) {
        n++;
        if (n == 3) {
            break;
        }
    }
    println(n); // expect: 3

    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            if (j == 1) {
                continue;
            }
            if (i == 2) {
                break;
            }
            println(i * 10 + j);
        }
    }
    // expect: 0
    // expect: 2
    // expect: 10
    // expect: 12

    int grade = 72;
    if (grade >= 80) {
        println("A");
    } else if (grade >= 70) {
        println("B"); // expect: B
    } else {
        println("C");
    }

    bool done = false;
    int count = 0;
    while (!done) {
        count += 1;
        done = count >= 4 || count < 0;
    }
    println(count); // expect: 4
}
