// vcpkg から取得した C++ のライブラリ（fmt）を kirsch から使う（docs/spec.md §9、§11.2）
import cpp "<fmt/format.h>";
import cpp "report.hpp";

// fmt の型を、そのまま kirsch の値として使う
extern cpp "fmt" {
    struct format_int {
        format_int(i64 value);
        usize size() const;
        string str() const;
    }
}

// プロジェクトの C++ のソース（src/report.cpp）のラッパー
extern cpp {
    string money(f64 amount);
    string table_row(string name, i32 count, f64 price);
}

struct Item {
    string name;
    i32 count;
    f64 price;
}

void main() {
    List<Item> items = [
        Item{"apple", 3, 120.0},
        Item{"melon", 1, 980.5},
        Item{"tea", 12, 45.25},
    ];
    f64 total = 0.0;
    for (auto item in items) {
        println(table_row(item.name, item.count, item.price));
        total += f64(item.count) * item.price;
    }
    // expect: apple      3    120.00
    // expect: melon      1    980.50
    // expect: tea       12     45.25
    println(money(total));                  // expect: 1883.50 円
    format_int digits = format_int(1234567890);
    println("{digits.str()} は {digits.size()} 桁"); // expect: 1234567890 は 10 桁
}
