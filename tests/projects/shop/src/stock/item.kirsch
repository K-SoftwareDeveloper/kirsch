// モジュール stock.item: 商品とその種類
public enum Category { Food, Tool, Book }

public string category_name(Category c) {
    return match (c) {
        Food => "食品",
        Tool => "道具",
        Book => "本",
    };
}

public struct Item {
    string name;
    Category category;
    int price;
    int stock;

    int value() const => price * stock;
}
