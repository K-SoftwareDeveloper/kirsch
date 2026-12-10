# スナップショットテスト

このディレクトリの `*.kirsch` は、1ファイルが1つのテストになる（docs/tech-stack.md §2.5）。
各ファイルは `kirsch run <file>` で実行され、ファイル中のコメントに書いた期待値と比べられる。

生成した C++ は警告をエラーにしてコンパイルする（`KIRSCH_CXXFLAGS="-Wall -Wextra ... -Werror"` を設定して実行する。`tests/snapshot/CMakeLists.txt`）。生成コードの警告は kirsch のバグとして扱う。

## 書き方

### 実行結果を期待する: `// expect:`

```
void main() {
    println(1 + 2);   // expect: 3
    println("hello"); // expect: hello
}
```

- `// expect:` 1つが標準出力の1行に当たる。ファイルの上から順に、出力の各行と比べる。
- 出力は過不足なく一致しなければならない（期待していない行が出ても不合格）。
- 終了コードは 0 でなければならない。
- コロンの直後の空白1つは区切りとして読み飛ばす。それより後の先頭の空白は出力の一部として比べる。行末の空白は無視する。
- `// expect:` の後ろに何も書かなければ空行を期待する。

### コンパイルエラーを期待する: `// expect-error:`

```
void main() {
    i32 a = 10;
    i64 b = a; // expect-error: E0123
}
```

- コンパイル（`kirsch run`）が失敗し（終了コードが 0 以外）、書いたエラーコードがすべて標準エラー出力に現れれば合格。
- エラーコードは1行に1つ。複数のエラーを期待するときは行を分けて書く。
- エラーコードは単語として探す（`E0123` は `E01234` に一致しない）。
- 今のところ、エラーの出る行番号までは比べない。

### 警告を期待する: `// expect-warning:`

```
void main() {
    match (true) {
        _ => println(1),
        true => println(2), // expect-warning: W0001
    }
}
```

- 書いた警告コードがすべて標準エラー出力に現れれば合格（探し方は `// expect-error:` と同じ）。
- `// expect:` か `// expect-error:` と一緒に書ける。一緒に書いたほうの期待値も満たす必要がある。
- `// expect-warning:` だけを書いたファイルは、コンパイルが成功し（終了コード 0）、何も出力しないことを期待する。

### 決まり

- 1つのファイルに `// expect:` と `// expect-error:` を混ぜることはできない。
- どちらも書いていないファイルは不合格になる（期待値の書き忘れを防ぐため）。
- `// expect` で始まるのにどちらにも当たらない書き方（`// expect 42` など）は書き損じとして不合格になる。

## 実行

```sh
cmake --build --preset debug
ctest --preset debug -L snapshot          # スナップショットテストだけ
ctest --preset debug -R '^snapshot/hello' # 1件だけ
```

ファイルを追加・削除すると、次のビルドで自動的にテストが登録し直される。

テストを1件、手で実行することもできる。

```sh
build/debug/tests/snapshot/kirsch_snapshot_runner build/debug/compiler/kirsch tests/cases/hello.kirsch
```

仕組み自体のテストは `tests/snapshot/selftest/` にあり、本物のコンパイラの代わりに偽のコンパイラ（`fake_kirsch.cpp`）を使う。
