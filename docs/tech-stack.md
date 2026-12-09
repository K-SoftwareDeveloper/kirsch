# kirsch 技術スタック (v1.0)

> 状態: 確定（2026-12-07）。
> 最終更新: 2026-12-07
> 前提: 言語仕様は [spec.md](spec.md) v0.2

---

## 1. 全体構成

kirsch のリポジトリで作るものは次の3つ。

| 成果物 | 内容 | 実装言語 |
|---|---|---|
| **`kirsch` コマンド** | コンパイラとビルドツールを1つのバイナリにまとめたもの（`kirsch build` の中でコンパイラが動く） | C++23 |
| **ランタイムライブラリ** (`kirsch-rt`) | 生成された C++ コードが使う型（`Rc`, `Arc`, COW の `String` / `List` など） | C++23（ヘッダ中心） |
| **標準ライブラリ** (`std`) | `std.io`, `std.collections` などの kirsch で書いた部分 | kirsch + 一部 C++ |

```
 kirsch build
   ├─ 1. kirsch.toml を読む
   ├─ 2. .ks → (字句解析 → 構文解析 → 意味解析 → KIR → C++ 生成) → .hpp/.cpp
   ├─ 3. ビルド用ディレクトリに CMakeLists.txt と vcpkg.json を生成
   └─ 4. CMake + Ninja + vcpkg を呼んで C++ をコンパイル・リンク
```

---

## 2. kirsch コンパイラ本体

### 2.1 言語・ビルド

| 項目 | 選定 | 理由 |
|---|---|---|
| 実装言語 | **C++23** | spec §2 で決定済み。生成先と同じ言語なので、ランタイムの知識を共有できる |
| 対応する C++ コンパイラ | **Clang 19 以上 / GCC 14 以上**（開発は Clang が中心） | `std::expected`, `std::print`, `std::format` が揃う最低ライン。Clang 18 は `__cpp_concepts` が古く、libstdc++ の `<expected>` が使えない |
| ビルドシステム | **CMake + Ninja**（`CMakePresets.json` を使う） | C++ の定番。vcpkg との相性がよい |
| 依存ライブラリの取得 | **vcpkg**（manifest モード） | kirsch 本体と同じ仕組みを自分でも使う |
| 例外 | **コンパイラ本体でも使わない**（`std::expected` で返す） | kirsch の方針と揃える。ライブラリは例外なしの設定で使う |

### 2.2 字句解析・構文解析

| 項目 | 選定 | 理由 |
|---|---|---|
| 字句解析 | **手書き** | 文字列補間 `"{x}"` やネストしたコメントを素直に扱える |
| 構文解析 | **手書きの再帰下降 + 式は Pratt パーサ** | エラーからの回復と、わかりやすいエラーメッセージを作りやすい。パーサジェネレータに依存しない（Clang, rustc, Swift も手書き） |
| AST のメモリ | 自前のアリーナアロケータ | AST はコンパイル中ずっと生きるので、まとめて確保・まとめて解放するのが速くて簡単 |

### 2.3 意味解析・中間表現・コード生成

- 名前解決 → 型検査 → 所有権 / 最後の使用の解析 → **KIR**（型付き中間表現）→ C++ 生成、の順に段階を分ける。
- C++ の生成は文字列の組み立て（テンプレートエンジンなどは使わない）。`#line` を出力する。
- エラーメッセージは rustc 風（ソースの該当行を表示して下線を引く）。色は ANSI エスケープを直接出す。

### 2.4 外部ライブラリ（vcpkg で取得）

| 用途 | ライブラリ | 備考 |
|---|---|---|
| コマンドライン引数 | **CLI11** | サブコマンド（`build` / `run` / `add` …）を扱いやすい |
| TOML の読み書き | **toml++** | `kirsch.toml` / `kirsch.lock` 用。`TOML_EXCEPTIONS=0` で使う |
| JSON の生成 | **nlohmann/json** | `vcpkg.json` の生成、将来の LSP 用。`JSON_NOEXCEPTION` で使う |
| 子プロセスの起動 | **reproc++** | C++ コンパイラ・CMake・vcpkg の呼び出し |
| ハッシュ | **xxHash** | 差分ビルド（変更されたモジュールの検出） |
| テスト | **Catch2 v3** | 単体テスト |
| ヘッダ解析（Phase 2） | **libclang**（システムの LLVM を使う） | vcpkg の LLVM はビルドが非常に重いので使わない。Phase 1 では不要 |

文字列の書式化は C++23 標準の `std::format` / `std::print` を使い、`fmt` には依存しない。

### 2.5 テスト

| 種類 | 方法 |
|---|---|
| 単体テスト | Catch2（字句解析・構文解析など部品ごと） |
| スナップショットテスト | `tests/cases/*.ks` をコンパイル・実行し、期待する出力と比べる。コメントに期待値を書く（`// expect: 42`、`// expect-error: E0123`） |
| 生成コードの検査 | 生成した C++ を `-Wall -Werror` でコンパイルする。**生成コードのコンパイルエラーは kirsch のバグ**（spec §2） |
| メモリ安全性 | デバッグビルドで AddressSanitizer / UndefinedBehaviorSanitizer を有効にしてテストを回す |

### 2.6 コード品質

- `clang-format`（スタイルは設定ファイルで固定）
- `clang-tidy`
- CI: GitHub Actions（Linux / Clang と GCC の両方でビルド・テスト）

---

## 3. ランタイムライブラリ (`kirsch-rt`)

- **C++ 標準ライブラリ以外には依存しない。** kirsch で作ったプログラムに余計な依存を持ち込まないため。
- `-fno-exceptions` でコンパイルできるように作る。

| kirsch の機能 | ランタイムでの実装 |
|---|---|
| `class` | `kirsch::Rc<T>`（非アトミックの参照カウント） |
| `shared class` | `kirsch::Arc<T>`（アトミックの参照カウント） |
| `weak T?` | `kirsch::Weak<T>` |
| `string` | 自前の COW 文字列（UTF-8、短い文字列はヒープを使わない SSO） |
| `List<T>` / `Map<K,V>` / `Set<T>` | 最初は `std::vector` / `std::unordered_map` を COW で包む。性能は後で改善 |
| `T?` | `std::optional<T>`（参照型は null ポインタで表現） |
| `Result<T, E>` | `std::expected<T, E>` |
| 文字列補間 | `std::format` |
| `panic` | メッセージを出して `std::abort()`。デバッグビルドではスタックトレースを表示（`std::stacktrace`） |
| スレッド | `std::jthread` の上に `thread.scope`、自前のスレッドプール（`par_map` 用）、`Mutex<T>`、`Channel<T>`、`Atomic<T>` |

---

## 4. ビルドツールとしての `kirsch`

### 4.1 C++ のビルド方法

**内部で CMake を使う（ユーザーからは見えない）。**

- `kirsch build` は `.ks` から C++ を生成した後、ビルド用ディレクトリ（`target/`）に `CMakeLists.txt` と `vcpkg.json` を生成して、CMake + Ninja でビルドする。
- 理由: vcpkg のライブラリの多くは CMake 用の設定（`find_package`）しか提供していない。インクルードパスやリンク順を正しく得るには CMake を通すのが最も確実。
- 代償: ユーザーの環境に CMake と Ninja が必要になる（`kirsch` が起動時に確認し、なければ案内を出す）。

不採用の案: CMake を使わず、`kirsch` が Ninja のビルドファイルを直接生成し、ライブラリの情報は vcpkg がインストールした pkg-config ファイルから読む。CMake は不要になるが、pkg-config ファイルを持たないライブラリが使えない。

### 4.2 vcpkg の扱い

- 環境変数 `VCPKG_ROOT` があればそれを使う。なければ `kirsch` が初回に `~/.kirsch/vcpkg` へ自動で取得する（ユーザーが vcpkg を自分で入れなくてもよい）。
- `kirsch.lock` に vcpkg のベースライン（コミット）を記録し、同じバージョンのライブラリでビルドできるようにする。

### 4.3 差分ビルド

- `.ks` → C++ の変換: モジュールごとにソースと依存先のハッシュ（xxHash）を記録し、変わったものだけ変換し直す。
- C++ のコンパイル: Ninja に任せる。
- `ccache` があれば自動で使う。リンカは `mold` → `lld` → システムのもの、の順に見つかったものを使う。
- 今の実装（仮決め）: モジュールの間で型を共有するので、変換するときはすべてのモジュールを変換する。入力（kirsch のバージョン・kirsch.toml・`src/` の .ks すべて）のハッシュが前回と同じなら変換を省き、変換したら生成したファイルのうちハッシュが変わったものだけを書き込む（Ninja は書き込んだファイルとそれをインクルードするものだけをコンパイルし直す）。記録は `target/kirsch-state.txt`。変換を省いたときは前回の警告を表示し直さない。`ccache` は環境変数 `KIRSCH_NO_CCACHE` で止められる。

---

## 5. エディタ対応（将来）

| 項目 | 方針 |
|---|---|
| シンタックスハイライト | tree-sitter の文法を用意する |
| LSP サーバー | `kirsch lsp` としてコンパイラに組み込む（意味解析の結果を使い回す） |
| VS Code 拡張 | LSP と tree-sitter ができてから |

---

## 6. 対象プラットフォーム

**最初は Linux (x86_64) だけに対応し、macOS → Windows の順に広げる。**
Windows はパス、プロセスの起動、MSVC の C++23 対応状況など、考えることが多いので後回しにする。

---

## 7. リポジトリ構成（案）

```
kirsch/
├── CMakeLists.txt
├── CMakePresets.json
├── vcpkg.json
├── compiler/            # kirsch コマンド本体
│   ├── source/          # ソースファイルの読み込み・位置情報（行・列）
│   ├── lexer/
│   ├── parser/
│   ├── ast/
│   ├── sema/            # 名前解決・型検査・所有権解析
│   ├── kir/             # 中間表現
│   ├── codegen/         # C++ 生成
│   ├── diag/            # エラーメッセージ
│   └── driver/          # kirsch build / run / add などのコマンド
├── runtime/include/kirsch/   # ランタイムライブラリ (kirsch-rt)
├── std/                 # 標準ライブラリ (.ks)
├── tests/
│   ├── unit/            # Catch2
│   └── cases/           # スナップショットテスト (.ks)
└── docs/
    ├── spec.md
    └── tech-stack.md
```

---

## 8. 開発環境の現状（2026-12-07 時点）

| ツール | 状態 |
|---|---|
| Clang | 23.1.5 ✔ |
| GCC | 16.2.1 ✔ |
| CMake | 4.5.1 ✔ |
| Ninja | 1.13.2 ✔ |
| libclang | 23.1 ✔（Phase 2 で使う） |
| git | 2.56.1 ✔ |
| vcpkg | 2026-11-30 ✔（`~/.local/share/vcpkg`、`VCPKG_ROOT` を設定） |
| mold / lld / ccache | 未導入（なくても動く） |

---

## 9. 決定事項

| # | 項目 | 決定 |
|---|---|---|
| 1 | 最初に対応するプラットフォーム | Linux (x86_64) のみ |
| 2 | C++ のビルド方法 | 内部で CMake を使う（§4.1） |
| 3 | 対応する C++ コンパイラの最低バージョン | Clang 19 / GCC 14（当初は Clang 18 としたが、Clang 18 は libstdc++ の `std::expected` を使えないため引き上げた） |
| 4 | バージョン管理・CI | git + GitHub Actions |
| 5 | ライセンス | MIT / Apache-2.0 のデュアルライセンス |
