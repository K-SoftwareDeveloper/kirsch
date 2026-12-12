// モジュール stock.inventory: 在庫の管理。同じパッケージの stock.item を使う
import stock.item { Item, Category };

public enum SellError {
    NotFound(string name),
    OutOfStock(string name, int left),
}

public class Inventory {
    List<Item> items = [];

    public void add(Item it) {
        items.push(it);
    }

    // name の商品の位置。なければ -1
    int index_of(string name) const {
        for (int i = 0; i < items.len; i++) {
            if (items[i].name == name) {
                return i;
            }
        }
        return -1;
    }

    public Item? find(string name) const {
        int i = index_of(name);
        if (i < 0) {
            return null;
        }
        return items[i];
    }

    // count 個売って、売り上げを返す
    public Result<int, SellError> sell(string name, int count) {
        int i = index_of(name);
        if (i < 0) {
            return Err(SellError.NotFound(name));
        }
        if (items[i].stock < count) {
            return Err(SellError.OutOfStock(name, items[i].stock));
        }
        items[i].stock -= count;
        return Ok(items[i].price * count);
    }

    public int total_value() const => items.map((Item it) => it.value()).reduce(0, (int a, int b) => a + b);

    public int count_of(Category c) const => items.filter((Item it) => it.category == c).len;

    public List<Item> all() const => items;
}
