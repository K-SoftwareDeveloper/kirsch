# kirsch 実装タスク (v0.1)

> 前提: [spec.md](spec.md) v0.2 / [tech-stack.md](tech-stack.md) v1.0
> 最終更新: 2026-12-07

---

## 進め方の方針

1. **最初に「端から端まで動く最小のもの」を作る。** `.ks` → C++ → 実行ファイルの流れを M1 で通し、以降は機能を1つずつ足していく。
2. **各マイルストーンの最後に、動くサンプルプログラムを置く。** そのサンプルがスナップショットテスト（`tests/cases/`）で通れば完了とする。
3. **最適化は後回し。** 例えば「最後の使用でムーブする」最適化は M6 まで入れず、それまでは常にコピーする（動作は正しい）。
4. **ビルドの仕組みは段階的に。** M1〜M6 は単一ファイルを `clang++` で直接コンパイルし、M7 で CMake を使う本来の仕組みに置き換える。

## 全体の流れ

```
M0 基盤 ─▶ M1 最小の言語 ─▶ M2 値型 ─▶ M3 参照型 ─▶ M4 enum/エラー処理
                                                            │
   M9 並列処理 ◀─ M8 C++連携 ◀─ M7 モジュール/ビルド ◀─ M6 所有権 ◀─ M5 ジェネリクス/ラムダ
       │
       ▼
  M10 標準ライブラリ・仕上げ ─▶ v0.1 リリース
```

---

## M0: プロジェクト基盤

- [ ] ライセンスファイルを追加（`LICENSE-MIT`, `LICENSE-APACHE`）、`README.md`
- [ ] `.gitignore`, `.clang-format`, `.clang-tidy`
- [ ] vcpkg を導入（開発環境）
- [ ] `CMakeLists.txt` / `CMakePresets.json`（`debug`, `release`, `asan` の3つ）/ `vcpkg.json`
- [ ] `compiler/` に空の `kirsch` コマンド（CLI11 で `kirsch --version` が動く）
- [ ] `runtime/include/kirsch/` の雛形（ヘッダだけのライブラリとして CMake に登録）
- [ ] Catch2 の単体テストが1つ通る
- [ ] スナップショットテストの実行の仕組み（`tests/cases/*.ks` を読み、`// expect:` / `// expect-error:` と比べる）
- [ ] GitHub Actions: Clang / GCC の両方でビルド・テスト、ASan 付きのテスト

**完了条件:** CI が緑になる。

---

## M1: 最小の言語（Hello World と整数の計算）

対象: 関数、`int` などの整数・`bool`、四則演算・比較・論理演算、変数、`if` / `while` / C スタイルの `for`、`return`、`println`（整数と文字列リテラルだけ）。

- [ ] ソース管理: ファイルの読み込み、位置情報（行・列）
- [ ] エラーメッセージの土台（`diag/`）: 該当行を表示して下線を引く、エラーコード
- [ ] 字句解析: 識別子・予約語・数値リテラル（`_` 区切り、16進・2進、型サフィックス）・文字列リテラル・記号・コメント
- [ ] AST の定義とアリーナアロケータ
- [ ] 構文解析: 関数宣言・文・式（Pratt パーサ）。エラーから回復して複数のエラーを報告できる
- [ ] 意味解析: 名前解決（スコープ）、型検査（暗黙の型変換なし、リテラルの型決定）、未初期化変数の検査
- [ ] KIR の定義と AST → KIR の変換
- [ ] C++ 生成: 関数・文・式、`#line` の出力
- [ ] ランタイム: `println`、`panic`、整数オーバーフローの検出（デバッグビルド）
- [ ] `kirsch build file.ks` / `kirsch run file.ks`（単一ファイル、`clang++` / `g++` を直接呼ぶ）

**サンプル:** FizzBuzz、フィボナッチ数（再帰）

---

## M2: 値型・const・文字列・コレクション

- [ ] 浮動小数（`f32`, `f64`）、`char`、明示的な型変換 `i64(x)`
- [ ] `const` 変数（再代入の禁止）
- [ ] `struct`: フィールド、デフォルト値、`Vec2{...}` と名前付き初期化、メソッド、`const` メソッドの検査、演算子オーバーロード、static メンバ
- [ ] 関数: `=>` の短い書き方、デフォルト引数、名前付き引数、オーバーロード
- [ ] `ref` 引数（呼び出し側の `ref` も必須）、`ref` なしの引数は読み取り専用
- [ ] ランタイム: COW の `string`（SSO 付き）
- [ ] 文字列補間 `"{x}"` と書式指定 `"{pi:.2}"`、raw 文字列、複数行文字列
- [ ] ランタイム: COW の `List<T>`、リストリテラル `[1, 2, 3]`、添字アクセス（範囲外は `panic`）
- [ ] 範囲 for `for (auto x in list)`、範囲 `0..10`、`auto` による型推論
- [ ] 値型の `T?`（`std::optional`）
- [ ] `defer`

**サンプル:** 2次元ベクトルの計算、単語の出現回数を数える（`List` と `string` を使う）

---

## M3: 参照型（class と ARC）

- [ ] ランタイム: `kirsch::Rc<T>`、`kirsch::Weak<T>`
- [ ] `class`: 生成 `Node(1)`、コンストラクタ、デストラクタ、アクセス修飾子（`public` / `private` / `protected`）、`this`
- [ ] スコープの終わりでデストラクタが確実に呼ばれることのテスト（RAII）
- [ ] null 安全: 参照型は null にならない、`T?`、`?.`、`??`、`if (File f = opt)` での取り出し
- [ ] `weak T?`
- [ ] 継承（単一）、`virtual` / `override` の検査
- [ ] `interface`: 宣言、class / struct での実装、動的ディスパッチ（`Drawable` 型の値）
- [ ] ランタイム: `Map<K,V>` / `Set<T>`（COW）、`for (auto (k, v) in map)`

**サンプル:** 木構造（親を `weak` で持つ）、図形クラスの継承と面積計算

---

## M4: enum・パターンマッチ・エラー処理

- [ ] 単純な `enum`（`Red, Green, Blue`）
- [ ] 値を持つ `enum`（直和型）の C++ 生成（タグ付き共用体）
- [ ] `match` 式: パターン（enum のケース、分解、リテラル、`_`）、網羅性の検査
- [ ] `Result<T, E>`（`std::expected`）、`Ok` / `Err`
- [ ] `?` 演算子（`Result` と Optional）、使えない関数での使用をエラーにする
- [ ] `Result` の戻り値を無視したときの警告
- [ ] `unwrap()` など、失敗すると `panic` するメソッド

**サンプル:** 簡単な式の電卓（字句解析 → 構文木 → 評価、エラーは `Result` で返す）

---

## M5: ジェネリクスとラムダ

- [ ] ジェネリック関数・struct・class（単相化、C++ テンプレートとして出力）
- [ ] interface による制約 `T: Comparable` と宣言時の検査
- [ ] ラムダ: 書き方 3 種類、引数の型推論、関数型 `fn(int) -> int`
- [ ] 自動キャプチャ（値型はコピーで読み取り専用、参照型は共有）
- [ ] `[ref x]` キャプチャと、非エスケープ / `escaping` の検査
- [ ] コレクションのメソッド: `map` / `filter` / `reduce` / `sort` / `find` / `any` / `all` / `zip` / `enumerate`

**サンプル:** ジェネリックな `Stack<T>`、リストの集計を `map` / `filter` / `reduce` で書く

---

## M6: 所有権の解析と unique struct

- [ ] 「最後の使用」の解析（制御フローグラフの上で行う）
- [ ] 最後の使用でのムーブ最適化（生成コードに `std::move` を挿入）
- [ ] `unique struct`: コピーの禁止、所有権の移動、移動後の使用をエラーにする
- [ ] 引数の扱い: 値で受ける（所有権を受け取る）/ `ref` / `const ref`
- [ ] 移動しなかった変数だけデストラクタを呼ぶこと
- [ ] `unique struct` をフィールドに持つ型の検査、コレクションの要素にした場合
- [ ] ラムダへの `unique struct` のキャプチャ（所有権が移る）

**サンプル:** ファイルハンドルを `unique struct` で包んで扱う

---

## M7: モジュールシステムとプロジェクトのビルド

- [ ] `kirsch.toml` の読み込み（toml++）
- [ ] `kirsch new`
- [ ] 複数ファイル: ディレクトリ → モジュールのパス、`import`、`import x { A, B }`、`public`
- [ ] 循環 import の検出とエラー（spec の未決事項 #13 をここで確定する）
- [ ] モジュールごとに `.hpp` / `.cpp` を生成
- [ ] ビルドの仕組みを置き換える: `target/` に `CMakeLists.txt` を生成し、CMake + Ninja でビルド
- [ ] 差分ビルド（xxHash でモジュールの変更を検出）、ccache・mold・lld の自動検出
- [ ] `kirsch run` / `kirsch build --release`
- [ ] kirsch パッケージへの依存（`[dependencies]`、git から取得）と `kirsch.lock`

**サンプル:** 複数モジュールに分かれたプロジェクトを `kirsch new` から作って `kirsch run` する

---

## M8: C++ 連携・unsafe

- [ ] `extern cpp { ... }` による C++ 宣言の手書き（Phase 1）と `import cpp "<header>"` のインクルード
- [ ] C++ の型を kirsch の値として扱う
- [ ] 境界で C++ 例外を捕まえて `panic` するラッパーの生成
- [ ] `unsafe` ブロック / `unsafe` 関数、生ポインタ `*T` / `*const T`、`&x`、参照外し、ポインタ演算、キャスト
- [ ] 生ポインタを扱う C++ 関数を `unsafe` の中でだけ呼べるようにする検査
- [ ] vcpkg 連携: `[cpp.dependencies]` から `vcpkg.json` を生成、vcpkg の自動取得（`~/.kirsch/vcpkg`）、ベースラインを `kirsch.lock` に記録
- [ ] `kirsch add` / `kirsch add --cpp`

**サンプル:** vcpkg から取得した C++ ライブラリ（例: `fmt` か `sdl3`）を kirsch から使う

---

## M9: 並行・並列処理

- [ ] ランタイム: `kirsch::Arc<T>`、COW 型の参照カウントをアトミックにする
- [ ] `shared class` とフィールドの検査（`const` かスレッド間で安全な型だけ）
- [ ] 「別スレッドに渡せる型か」の検査（普通の `class` を渡すとエラー）
- [ ] ランタイム: `Mutex<T>`、`Atomic<T>`、`Channel<T>`
- [ ] `std.thread`: `thread.scope`、`spawn`、`join`
- [ ] スレッドプールと `par_map` / `par_filter` / `par_for_each` / `par_reduce`
- [ ] ThreadSanitizer でのテストを CI に追加

**サンプル:** 画像処理風の重い計算を `par_map` で並列化して高速化を確認する

---

## M10: 標準ライブラリと仕上げ（v0.1 リリース）

- [ ] `std.string`（分割、置換、トリム、検索）、`std.math`、`std.io`（ファイル入出力を `Result` で返す）
- [ ] `std.test` と `kirsch test`
- [ ] `kirsch fmt`
- [ ] デバッグ: gdb / lldb で `.ks` の行が出ることの確認
- [ ] デバッグビルドでの循環参照リークの報告
- [ ] ドキュメント: 入門ガイド、言語リファレンス（spec を元に）
- [ ] v0.1 リリース

---

## v0.1 の後（将来）

- C++ ヘッダの自動取り込み（libclang、Phase 2）→ C++ テンプレートの直接利用（Phase 3）
- kirsch から C++ 向けヘッダを出力し、C++ 側から kirsch を呼べるようにする
- LSP サーバー（`kirsch lsp`）、tree-sitter 文法、VS Code 拡張
- macOS → Windows 対応
- async / await
- LLVM バックエンド（KIR から直接）
