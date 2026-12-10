# デバッガで kirsch のプログラムを調べる

kirsch は C++ を生成し、生成した C++ に `#line` で元の `.kirsch` のファイルと行を書き込む。そのため gdb や lldb では、C++ ではなく `.kirsch` の行でブレークポイントを置き、ステップ実行できる。

## ビルド

デバッグビルド（`--release` を付けない普段のビルド）は `-g -O0` でコンパイルする。そのままデバッガに渡せる。

```sh
kirsch build              # プロジェクト: target/debug/<名前>
kirsch build prog.kirsch      # ファイル 1 つ: ./prog
```

`--release` のビルドは最適化し、デバッグ情報を付けない。

## gdb

```sh
gdb ./prog
(gdb) break prog.kirsch:3        # .kirsch の行に置く
(gdb) run
(gdb) bt                     # 呼び出し元も .kirsch の行で出る
(gdb) next                   # 1 行ずつ進む（.kirsch の行）
(gdb) info locals
```

## lldb

```sh
lldb ./prog
(lldb) breakpoint set --file prog.kirsch --line 3
(lldb) run
(lldb) bt
(lldb) frame variable
```

## C++ での名前

デバッガには生成した C++ の名前が出る。今は次のとおり。

| kirsch | C++ の名前 | 例 |
|---|---|---|
| トップレベルの関数 | `ks::f_<名前>`（入口でないモジュールなら、モジュールを表す文字列が付く） | `ks::f_square`、`ks::f_3geo3vec_dot` |
| 引数・ローカル変数 | `v<番号>_<名前>` | `v0_x`、`v1_total` |
| struct / class のフィールド | `m_<名前>` | `p.m_x` |

関数の名前でブレークポイントを置くときは `break ks::f_square` と書く。変数を読むときは `print v0_x` のように C++ の名前で書く（kirsch の名前のまま読めるようにするのは今後の課題）。

## panic で止める

panic は普段、メッセージと `.kirsch` の位置を出して終了コード 101 で終わる。デバッガで panic した所のバックトレースを見たいときは、環境変数 `KIRSCH_PANIC=abort` を付けて実行する（`std::abort()` するので、デバッガがそこで止まる。コアダンプも取れる）。

```sh
KIRSCH_PANIC=abort gdb -ex run -ex bt ./prog
```

`break kirsch::rt::panic` でも止められる。

## 確かめていること

`tests/cli/debugger.cmake` が、gdb と lldb（入っていれば）でブレークポイント・バックトレース・変数の値が `.kirsch` の行で見えることを確かめている。
