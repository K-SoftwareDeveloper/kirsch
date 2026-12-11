# kirsch 実装タスク (v0.1)

> 前提: [spec.md](spec.md) v0.3 / [tech-stack.md](tech-stack.md) v1.0
> 最終更新: 2026-12-10
>
> **進捗は GitHub Issues で管理する**（各タスク末尾の `#番号` が Issue、マイルストーン M0〜M12・Future が各節に対応）。このファイルは全体像の把握用で、チェックボックスは更新しない。

---

## 進め方の方針

1. **最初に「端から端まで動く最小のもの」を作る。** `.kirsch` → C++ → 実行ファイルの流れを M1 で通し、以降は機能を1つずつ足していく。
2. **各マイルストーンの最後に、動くサンプルプログラムを置く。** そのサンプルがスナップショットテスト（`tests/cases/`）で通れば完了とする。
3. **最適化は後回し。** 例えば「最後の使用でムーブする」最適化は M6 まで入れず、それまでは常にコピーする（動作は正しい）。
4. **ビルドの仕組みは段階的に。** M1〜M6 は単一ファイルを `clang++` で直接コンパイルし、M7 で CMake を使う本来の仕組みに置き換える。

## 全体の流れ

```
M0 基盤 ─▶ M1 最小の言語 ─▶ M2 値型 ─▶ M3 参照型 ─▶ M4 enum/エラー処理
                                                            │
                                M7 モジュール/ビルド ◀─ M6 所有権 ◀─ M5 ジェネリクス/ラムダ
                                       │
                                       ▼
                 M10 標準ライブラリ・仕上げ ─▶ M11 LSP・VS Code ─▶ v0.1 リリース ─▶ M8 C++連携 ─▶ M9 並列処理
                                                                                              │
                                                                                              ▼
                                                                              M12 ゲーム開発向けライブラリ
```

> M8（C++ 連携）と M9（並行・並列処理）は v0.1（MVP）に含めず、v0.1 の後に実装する（2026-12-09 に決定）。
> LSP と VS Code 拡張（M11）は v0.1 に含め、リリースより先に作る（2026-12-09 に決定）。

---

## M0: プロジェクト基盤

- [ ] ライセンスファイルを追加（`LICENSE-MIT`, `LICENSE-APACHE`）、`README.md` (#1)
- [ ] `.gitignore`, `.clang-format`, `.clang-tidy` (#2)
- [ ] vcpkg を導入（開発環境） (#3)
- [ ] `CMakeLists.txt` / `CMakePresets.json`（`debug`, `release`, `asan` の3つ）/ `vcpkg.json` (#4)
- [ ] `compiler/` に空の `kirsch` コマンド（CLI11 で `kirsch --version` が動く） (#5)
- [ ] `runtime/include/kirsch/` の雛形（ヘッダだけのライブラリとして CMake に登録） (#6)
- [ ] Catch2 の単体テストが1つ通る (#7)
- [ ] スナップショットテストの実行の仕組み（`tests/cases/*.kirsch` を読み、`// expect:` / `// expect-error:` と比べる） (#8)
- [ ] GitHub Actions: Clang / GCC の両方でビルド・テスト、ASan 付きのテスト (#9)

**完了条件:** CI が緑になる。

---

## M1: 最小の言語（Hello World と整数の計算）

対象: 関数、`int` などの整数・`bool`、四則演算・比較・論理演算、変数、`if` / `while` / C スタイルの `for`、`return`、`println`（整数と文字列リテラルだけ）。

- [ ] ソース管理: ファイルの読み込み、位置情報（行・列） (#10)
- [ ] エラーメッセージの土台（`diag/`）: 該当行を表示して下線を引く、エラーコード (#11)
- [ ] 字句解析: 識別子・予約語・数値リテラル（`_` 区切り、16進・2進、型サフィックス）・文字列リテラル・記号・コメント (#12)
- [ ] AST の定義とアリーナアロケータ (#13)
- [ ] 構文解析: 関数宣言・文・式（Pratt パーサ）。エラーから回復して複数のエラーを報告できる (#14)
- [ ] 意味解析: 名前解決（スコープ）、型検査（暗黙の型変換なし、リテラルの型決定）、未初期化変数の検査 (#15)
- [ ] KIR の定義と AST → KIR の変換 (#16)
- [ ] C++ 生成: 関数・文・式、`#line` の出力 (#17)
- [ ] ランタイム: `println`、`panic`、整数オーバーフローの検出（デバッグビルド） (#18)
- [ ] `kirsch build file.kirsch` / `kirsch run file.kirsch`（単一ファイル、`clang++` / `g++` を直接呼ぶ） (#19)

**サンプル:** FizzBuzz、フィボナッチ数（再帰） (#20)

---

## M2: 値型・const・文字列・コレクション

- [ ] 浮動小数（`f32`, `f64`）、`char`、明示的な型変換 `i64(x)` (#21)
- [ ] `const` 変数（再代入の禁止） (#22)
- [ ] `struct`: フィールド、デフォルト値、`Vec2{...}` と名前付き初期化、メソッド、`const` メソッドの検査、演算子オーバーロード、static メンバ (#23)
- [ ] 関数: `=>` の短い書き方、デフォルト引数、名前付き引数、オーバーロード (#24)
- [ ] `ref` 引数（呼び出し側の `ref` も必須）、`ref` なしの引数は読み取り専用 (#25)
- [ ] ランタイム: COW の `string`（SSO 付き） (#26)
- [ ] 文字列補間 `"{x}"` と書式指定 `"{pi:.2}"`、raw 文字列、複数行文字列 (#27)
- [ ] ランタイム: COW の `List<T>`、リストリテラル `[1, 2, 3]`、添字アクセス（範囲外は `panic`） (#28)
- [ ] 範囲 for `for (auto x in list)`、範囲 `0..10`、`auto` による型推論 (#29)
- [ ] 値型の `T?`（`std::optional`） (#30)
- [ ] `defer` (#31)

**サンプル:** 2次元ベクトルの計算、単語の出現回数を数える（`List` と `string` を使う） (#32)

---

## M3: 参照型（class と ARC）

- [ ] ランタイム: `kirsch::Rc<T>`、`kirsch::Weak<T>` (#33)
- [ ] `class`: 生成 `Node(1)`、コンストラクタ、デストラクタ、アクセス修飾子（`public` / `private` / `protected`）、`this` (#34)
- [ ] スコープの終わりでデストラクタが確実に呼ばれることのテスト（RAII） (#35)
- [ ] null 安全: 参照型は null にならない、`T?`、`?.`、`??`、`if (File f = opt)` での取り出し (#36)
- [ ] `weak T?` (#37)
- [ ] 継承（単一）、`virtual` / `override` の検査 (#38)
- [ ] `interface`: 宣言、class / struct での実装、動的ディスパッチ（`Drawable` 型の値） (#39)
- [ ] ランタイム: `Map<K,V>` / `Set<T>`（COW）、`for (auto (k, v) in map)` (#40)

**サンプル:** 木構造（親を `weak` で持つ）、図形クラスの継承と面積計算 (#41)

---

## M4: enum・パターンマッチ・エラー処理

- [ ] 単純な `enum`（`Red, Green, Blue`） (#42)
- [ ] 値を持つ `enum`（直和型）の C++ 生成（タグ付き共用体） (#43)
- [ ] `match` 式: パターン（enum のケース、分解、リテラル、`_`）、網羅性の検査 (#44)
- [ ] `Result<T, E>`（`std::expected`）、`Ok` / `Err` (#45)
- [ ] `?` 演算子（`Result` と Optional）、使えない関数での使用をエラーにする (#46)
- [ ] `Result` の戻り値を無視したときの警告 (#47)
- [ ] `unwrap()` など、失敗すると `panic` するメソッド (#48)

**サンプル:** 簡単な式の電卓（字句解析 → 構文木 → 評価、エラーは `Result` で返す） (#49)

---

## M5: ジェネリクスとラムダ

- [ ] ジェネリック関数・struct・class（単相化、C++ テンプレートとして出力） (#50)
- [ ] interface による制約 `T: Comparable` と宣言時の検査 (#51)
- [ ] ラムダ: 書き方 3 種類、引数の型推論、関数型 `fn(int) -> int` (#52)
- [ ] 自動キャプチャ（値型はコピーで読み取り専用、参照型は共有） (#53)
- [ ] `[ref x]` キャプチャと、非エスケープ / `escaping` の検査 (#54)
- [ ] コレクションのメソッド: `map` / `filter` / `reduce` / `sort` / `find` / `any` / `all` / `zip` / `enumerate` (#55)

**サンプル:** ジェネリックな `Stack<T>`、リストの集計を `map` / `filter` / `reduce` で書く (#56)

---

## M6: 所有権の解析と unique struct

- [ ] 「最後の使用」の解析（制御フローグラフの上で行う） (#57)
- [ ] 最後の使用でのムーブ最適化（生成コードに `std::move` を挿入） (#58)
- [ ] `unique struct`: コピーの禁止、所有権の移動、移動後の使用をエラーにする (#59)
- [ ] 引数の扱い: 値で受ける（所有権を受け取る）/ `ref` / `const ref` (#60)
- [ ] 移動しなかった変数だけデストラクタを呼ぶこと (#61)
- [ ] `unique struct` をフィールドに持つ型の検査、コレクションの要素にした場合 (#62)
- [ ] ラムダへの `unique struct` のキャプチャ（所有権が移る） (#63)

**サンプル:** ファイルハンドルを `unique struct` で包んで扱う (#64)

---

## M7: モジュールシステムとプロジェクトのビルド

- [ ] `kirsch.toml` の読み込み（toml++） (#65)
- [ ] `kirsch new` (#66)
- [ ] 複数ファイル: ディレクトリ → モジュールのパス、`import`、`import x { A, B }`、`public` (#67)
- [ ] 循環 import の検出とエラー（spec の未決事項 #13 をここで確定する） (#68)
- [ ] モジュールごとに `.hpp` / `.cpp` を生成 (#69)
- [ ] ビルドの仕組みを置き換える: `target/` に `CMakeLists.txt` を生成し、CMake + Ninja でビルド (#70)
- [ ] 差分ビルド（xxHash でモジュールの変更を検出）、ccache・mold・lld の自動検出 (#71)
- [ ] `kirsch run` / `kirsch build --release` (#72)
- [ ] kirsch パッケージへの依存（`[dependencies]`、git から取得）と `kirsch.lock` (#73)

**サンプル:** 複数モジュールに分かれたプロジェクトを `kirsch new` から作って `kirsch run` する (#74)

---

## M8: C++ 連携・unsafe（v0.1 の後）

- [ ] `extern cpp { ... }` による C++ 宣言の手書き（Phase 1）と `import cpp "<header>"` のインクルード (#75)
- [ ] C++ の型を kirsch の値として扱う (#76)
- [ ] 境界で C++ 例外を捕まえて `panic` するラッパーの生成 (#77)
- [ ] `unsafe` ブロック / `unsafe` 関数、生ポインタ `*T` / `*const T`、`&x`、参照外し、ポインタ演算、キャスト (#78)
- [ ] 生ポインタを扱う C++ 関数を `unsafe` の中でだけ呼べるようにする検査 (#79)
- [ ] vcpkg 連携: `[cpp.dependencies]` から `vcpkg.json` を生成、vcpkg の自動取得（`~/.kirsch/vcpkg`）、ベースラインを `kirsch.lock` に記録 (#80)
- [ ] `kirsch add` / `kirsch add --cpp` (#81)

**サンプル:** vcpkg から取得した C++ ライブラリ（例: `fmt` か `sdl3`）を kirsch から使う (#82)

---

## M9: 並行・並列処理（v0.1 の後）

- [ ] ランタイム: `kirsch::Arc<T>`、COW 型の参照カウントをアトミックにする (#83)
- [ ] `shared class` とフィールドの検査（`const` かスレッド間で安全な型だけ） (#84)
- [ ] 「別スレッドに渡せる型か」の検査（普通の `class` を渡すとエラー） (#85)
- [ ] ランタイム: `Mutex<T>`、`Atomic<T>`、`Channel<T>` (#86)
- [ ] `std.thread`: `thread.scope`、`spawn`、`join` (#87)
- [ ] スレッドプールと `par_map` / `par_filter` / `par_for_each` / `par_reduce` (#88)
- [ ] ThreadSanitizer でのテストを CI に追加 (#89)

**サンプル:** 画像処理風の重い計算を `par_map` で並列化して高速化を確認する (#90)

---

## M10: 標準ライブラリと仕上げ（v0.1 リリース）

- [ ] `std.string`（分割、置換、トリム、検索）、`std.math`、`std.io`（ファイル入出力を `Result` で返す） (#91)
- [ ] `std.test` と `kirsch test` (#92)
- [ ] `kirsch fmt` (#93)
- [ ] デバッグ: gdb / lldb で `.kirsch` の行が出ることの確認 (#94)
- [ ] デバッグビルドでの循環参照リークの報告 (#95)
- [ ] ドキュメント: 入門ガイド、言語リファレンス（spec を元に） (#96)
- [ ] v0.1 リリース (#97)

---

## M11: LSP と VS Code 拡張（v0.1）

方針は [tech-stack.md §5](tech-stack.md#5-エディタ対応)。

- [ ] `kirsch lsp` の土台: 標準入出力の JSON-RPC、`initialize` / `shutdown` / `exit`、ドキュメントの同期（全文）、位置の変換（UTF-8 / UTF-16） (#145)
- [ ] 診断: 開いたファイル・変更したファイルを解析し（プロジェクトなら全モジュール）、`publishDiagnostics` で送る (#146)
- [ ] 整形: `textDocument/formatting`（`kirsch fmt` の整形器を使う） (#147)
- [ ] ホバー: カーソル位置の式の型と、名前の宣言の形を表示する (#148)
- [ ] VS Code 拡張: `kirsch lsp` の起動、TextMate 文法による色付け、`.kirsch` の関連付け、`.vsix` の作成 (#149)
- [ ] ドキュメント: サイトとガイドにエディタの設定を書く、CHANGELOG (#150)

**完了条件:** VS Code で `.kirsch` を開くと色が付き、書き間違いに波線が出て、整形とホバーが使える。`tests/cli/lsp.cmake` が通る。

---

## M12: ゲーム開発向けライブラリ（GLFW・Vulkan。v0.1 の後）

C のライブラリを扱う言語の機能と、それを使って kirsch に同梱するライブラリ。同梱のライブラリは「生の層」（bindgen で生成した `extern cpp`）と「安全な層」（unsafe を書かずに使える kirsch のコード）の 2 段にする（2026-12-10 に決定）。

- [ ] `extern cpp` の定数と C の enum (#151)
- [ ] C の構造体をフィールドの名前で作る（`extern cpp` の struct のリテラル） (#152)
- [ ] C の関数ポインタの型とコールバック (#153)
- [ ] 固定長の配列（C の構造体の配列のフィールド） (#154)
- [ ] `kirsch bindgen`: C のヘッダから `extern cpp` の .kirsch を生成する（libclang） (#155)
- [ ] 同梱するライブラリの仕組み（標準のバインダーライブラリ） (#156)
- [ ] 標準ライブラリ: バイナリのファイル読み込みと時計 (#157)
- [ ] 同梱ライブラリ: GLFW（生の層と安全な層） (#158)
- [ ] 同梱ライブラリ: Vulkan（生の層と安全な層） (#159)

**サンプル:** GLFW で窓を開く・Vulkan で三角形を描く（examples/gfx/。CI ではオフスクリーンに lavapipe で描いて画素を確かめる） (#160)

**完了条件:** kirsch に同梱した GLFW / Vulkan のライブラリを使い、unsafe を書かずに窓を開いて Vulkan で三角形を描ける。

---

## v0.1 の後（将来）

- C++ ヘッダの自動取り込み（libclang、Phase 2）→ C++ テンプレートの直接利用（Phase 3） (#98)
- kirsch から C++ 向けヘッダを出力し、C++ 側から kirsch を呼べるようにする (#99)
- LSP の残りの機能（定義へ移動・参照・補完・シンボル・リネーム）、tree-sitter 文法、VS Code 以外のエディタ、Marketplace への公開 (#100)
- macOS → Windows 対応 (#101)
  - [x] OS ごとに違う処理を `compiler/platform/` にまとめる（実行ファイルのパス、PATH と PATHEXT、端末、一時ディレクトリ、シグナル、共有ライブラリ）
  - [x] Windows: 実行ファイルの `.exe`、`-static`、vcpkg の MinGW の triplet、生成したプログラムの標準出力（バイナリモード・UTF-8）
  - [x] macOS: Apple Clang 17 以上、浮動小数の `from_chars` がない libc++
  - [x] `kirsch bindgen` の libclang（.dylib / .dll）、LSP の Windows の URI
  - [x] install.sh: Homebrew と MSYS2
  - [x] CI: macOS（Apple Clang）と Windows（MSYS2 の GCC）のジョブ
  - [ ] CI の macOS / Windows のジョブを通す（GitHub Actions で確かめる）
  - [ ] 同梱の gfx を macOS（MoltenVK）と Windows で動かす
  - [ ] Windows で ASCII でない文字を含むパス
  - [ ] サイト（site/）の「対応している OS」と macOS・Windows の入れ方を書き直す（CI で確かめてから、リリースのとき）
- async / await (#102)
- LLVM バックエンド（KIR から直接） (#103)
