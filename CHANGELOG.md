# 変更履歴

## v0.2.0（2026-12-10）

C++ との連携、並行・並列処理、C のライブラリを扱う機能と、ゲーム開発向けの同梱ライブラリ（GLFW・Vulkan）を加えた版。

### 言語

- `unsafe` ブロック / `unsafe` 関数、生ポインタ `*T` / `*const T`、`&x`、`*p`、ポインタ演算、`cast<T>(x)`
- C++ 連携（Phase 1）: `import cpp "<header>"`、`extern cpp "名前空間" { ... }` で C++ の関数と型を宣言して使う
  - C++ の型は kirsch の値として扱う（コンストラクタ・メソッド・static・フィールド・演算子）
  - C++ の例外は境界で捕まえて panic する（呼んだ .ks の行を表示する）
  - 生ポインタを受け渡す C++ の関数は `unsafe` の中でだけ呼べる
- 並行・並列処理
  - `shared class`（参照カウントがアトミックで、別のスレッドと共有できる class）と `const` のフィールド
  - 別のスレッドに渡せない値（普通の class など）を渡すとコンパイルエラー
  - `Mutex<T>`・`Atomic<T>`・`Channel<T>`
  - `std.thread`: `thread.scope`・`spawn`・`join`（構造化並行性）
  - 並列版のメソッド `par_map`・`par_filter`・`par_for_each`・`par_reduce`（スレッドプール）
- C のライブラリを扱う機能
  - `extern cpp` の定数（C のマクロ・enum の値）。C の enum は整数として扱う
  - C の構造体をフィールドの名前で作る（`Event{mode: 1}`。書かなかったフィールドは 0）
  - C の関数ポインタの型 `extern fn(...)` と、トップレベルの関数のコールバック
  - 固定長の配列 `T[N]`
  - `xs.as_ptr()` / `as_mut_ptr()`、`s.c_bytes()`、`p.read_c_string()`
- `module` を予約語から外した

### 標準ライブラリ

- `std.io` の `read_bytes` / `write_bytes`、`s.bytes()`、`List<u8>` の `utf8()`
- `std.time`: `monotonic`・`millis`・`sleep`
- 同梱のライブラリ `gfx`（import するだけで使える）
  - `gfx.glfw`: 窓・キーボード・マウス（GLFW）
  - `gfx.vulkan`: Vulkan で描く（スワップチェーンで窓に、またはオフスクリーンに描いて画素を読む）
  - `gfx.raw.glfw` / `gfx.raw.vk`: 生の層
  - サンプル: examples/gfx/（窓を開く・三角形を描く）

### ツール

- `[cpp.dependencies]` の C/C++ ライブラリを vcpkg で取得してビルドする（ベースラインを `kirsch.lock` に記録）
- プロジェクトの `src/` の `.cpp` を一緒にコンパイルする
- `kirsch add <名前> --git / --path`、`kirsch add --cpp <名前>`
- CI で ThreadSanitizer を使ったテスト（`tsan` のプリセット）
- `kirsch bindgen`: C のヘッダから `extern cpp` の宣言を生成する（libclang を実行時に読み込む）
- `[system.dependencies]`: システムのライブラリを pkg-config で探して使う
- 同梱のライブラリ（`share/kirsch/lib`）を、import したときに自動で依存に加える
- kirsch を作り直したときに、生成した C++ を作り直す（入力のハッシュに kirsch の実行ファイルを含める）

## v0.1.0（2026-12-10）

kirsch の最初の公開版。`.ks` のソースを C++23 に変換し、C++ コンパイラでネイティブの実行ファイルにする。

### 言語

- 組み込み型（整数・浮動小数・`bool`・`char`・`string`）、タプル、暗黙の数値変換なし、整数のオーバーフロー検出（デバッグ）
- 関数（オーバーロード、デフォルト引数、名前付き引数、`=>` の短い本体、`ref` / `const ref` 引数）
- 制御構文（`if`・`while`・C スタイルと範囲の `for`・分割代入・`defer`）
- 値型の `struct`（メソッド、演算子オーバーロード、static メンバ、`const` メソッド）
- 参照型の `class`（参照カウント、デストラクタ、単一継承、`virtual` / `override`、アクセス修飾子、`weak`）
- `interface`（struct / class が実装。動的ディスパッチとジェネリクスの制約）
- null 安全（`T?`、`?.`、`??`、`if (T x = opt)`）
- 値を持てる `enum` と、網羅性を検査する `match`（入れ子のパターン、リテラル）
- エラー処理: `Result<T, E>`、`?` による伝播、`unwrap` / `expect` など、panic
- ジェネリクス（関数・struct・class、制約 `Equatable` / `Comparable` / interface、型引数の推論）
- ラムダと関数型（自動キャプチャ、`[ref x]`、`escaping`）、リストのメソッド（`map`・`filter`・`reduce`・`sort` など）
- コレクション `List<T>` / `Map<K, V>` / `Set<T>`（COW の値型）
- 所有権: 最後の使用でのムーブ、コピーできない `unique struct`（デストラクタあり）
- 文字列補間と書式指定
- モジュール（1 ファイル 1 モジュール、`public`、循環 import の検出）

### 標準ライブラリ

- 文字列・文字のメソッド（`trim`・`replace`・`find`・`lines`・`parse_int` など）
- `std.math`、`std.io`（ファイル入出力は `Result` で返す）、`std.test`
- 組み込み関数 `print` / `println`

### ツール

- `kirsch new` / `build` / `run` / `test` / `fmt`
- `kirsch.toml` によるパッケージと、パス・git の依存（`kirsch.lock`）
- CMake + Ninja による差分ビルド（変わったモジュールだけコンパイルし直す）
- `#line` による .ks の行でのデバッグ（gdb / lldb）
- デバッグビルドでの循環参照のリークの報告
- 色付きの診断メッセージ（エラーコード付き）
- `kirsch lsp`: 言語サーバー（診断・整形・ホバー）
- VS Code 拡張（`editors/vscode`。色付けと `kirsch lsp` の起動。`.vsix` で配布）

### v0.1 に含めないもの

- C++ 連携（`extern cpp`、`import cpp`、vcpkg の依存、`kirsch add`）と `unsafe`（M8）
- 並行・並列処理（M9）
- macOS / Windows 対応
- LSP の補完・定義への移動・参照の一覧・リネーム、VS Code 以外のエディタ向けの文法
