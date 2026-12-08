// サンプル: 単語の出現回数を数える（string・List・struct・T?・範囲 for・defer）
struct WordCount {
    string word;
    int count = 1;
}

// counts の中の word の位置。なければ null
int? index_of(List<WordCount> counts, string word) {
    for (auto i in 0..counts.len) {
        if (counts[i].word == word) {
            return i;
        }
    }
    return null;
}

// 空白と改行で区切った単語（空の単語は除く）
List<string> words_of(string text) {
    List<string> result = [];
    for (auto line in text.split("\n")) {
        for (auto word in line.split(" ")) {
            if (word.len > 0) {
                result.push(word);
            }
        }
    }
    return result;
}

List<WordCount> count_words(List<string> words) {
    List<WordCount> counts = [];
    for (auto word in words) {
        if (int i = index_of(counts, word)) {
            counts[i].count++;
        } else {
            counts.push(WordCount{word: word});
        }
    }
    return counts;
}

// 回数の多い順、同じ回数なら単語の辞書順に並べる（挿入ソート）
bool comes_before(WordCount a, WordCount b) {
    if (a.count != b.count) {
        return a.count > b.count;
    }
    return a.word < b.word;
}

void sort(ref List<WordCount> counts) {
    for (auto i in 1..counts.len) {
        WordCount current = counts[i];
        int j = i - 1;
        while (j >= 0 && comes_before(current, counts[j])) {
            counts[j + 1] = counts[j];
            j--;
        }
        counts[j + 1] = current;
    }
}

string bar(int n) {
    string s = "";
    for (auto i in 0..n) {
        s += "#";
    }
    return s;
}

void report(List<WordCount> counts, int limit) {
    println("--- 上位 {limit} 語 ---");
    defer println("---");
    for (auto i in 0..counts.len) {
        if (i == limit) {
            break;
        }
        WordCount wc = counts[i];
        println("{wc.word:<6}{wc.count:>3} {bar(wc.count)}");
    }
}

int main() {
    string text = """
        the quick brown fox jumps over the lazy dog
        the dog barks  and the fox runs
        a quick fox is a happy fox
        """;

    List<string> words = words_of(text);
    println("単語の数: {words.len}");      // expect: 単語の数: 23

    List<WordCount> counts = count_words(words);
    println("異なる単語の数: {counts.len}");    // expect: 異なる単語の数: 14

    sort(ref counts);
    report(counts, 5);
    // expect: --- 上位 5 語 ---
    // expect: fox     4 ####
    // expect: the     4 ####
    // expect: a       2 ##
    // expect: dog     2 ##
    // expect: quick   2 ##
    // expect: ---

    // 調べたい単語
    for (auto word in "fox cat the".split(" ")) {
        int n = 0;
        if (int i = index_of(counts, word)) {
            n = counts[i].count;
        }
        println("{word}: {n}");
    }
    // expect: fox: 4
    // expect: cat: 0
    // expect: the: 4

    // 一度だけ出てきた単語
    string once = "";
    for (auto wc in counts) {
        if (wc.count == 1) {
            if (once.len > 0) {
                once += ", ";
            }
            once += wc.word;
        }
    }
    println(once);  // expect: and, barks, brown, happy, is, jumps, lazy, over, runs
    return 0;
}
