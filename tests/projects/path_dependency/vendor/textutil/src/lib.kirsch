// パッケージ textutil の入口（`import textutil;` で読み込む）。
// パッケージの中の import は、そのパッケージの src/ を指す
import fmt.pad;

public string boxed(string s) => "[" + pad.left(s, 5) + "]";

public class Joiner {
    string sep;
    string text = "";
    int count = 0;

    public Joiner(string sep) {
        this.sep = sep;
    }

    public void add(string part) {
        if (count > 0) {
            text += sep;
        }
        text += part;
        count++;
    }

    public string result() const => text;
}
