// モジュール report: 表示の形を整える（名前は 10 文字の幅にそろえる。string の len は UTF-8 のバイト数）
import stock.item;
import stock.inventory { Inventory, SellError };

string pad_right(string s, int width) {
    string out = s;
    for (int i = s.len; i < width; i++) {
        out += " ";
    }
    return out;
}

public string row(item.Item it) {
    return "{pad_right(it.name, 10)} {item.category_name(it.category)} {it.price}円 x {it.stock}";
}

public void print_all(Inventory inv) {
    for (auto it in inv.all()) {
        println(row(it));
    }
    println("在庫の合計: {inv.total_value()}円");
}

public string sell_message(Result<int, SellError> r) {
    return match (r) {
        Ok(amount) => "売れた: {amount}円",
        Err(NotFound(name)) => "{name} は扱っていない",
        Err(OutOfStock(name, left)) => "{name} は残り {left} 個しかない",
    };
}
