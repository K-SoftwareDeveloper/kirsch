# kirsch for Emacs

Emacs 29 以降で kirsch を書くための設定です。[kirsch-mode.el](kirsch-mode.el) は、色付けと
字下げだけを持つ小さなメジャーモードで、言語の機能は Eglot（Emacs に組み込みの LSP クライアント）
から `kirsch lsp` を使います。

## 入れ方

kirsch-mode.el を `load-path` の通ったところに置き、`init.el` に次のように書きます。

```elisp
(require 'kirsch-mode)
(add-hook 'kirsch-mode-hook #'eglot-ensure)
```

`.kirsch` を開くと `kirsch lsp` が起動し、書き間違いの表示（Flymake）、ホバー（ElDoc）、
定義へ移動（`M-.`）、参照の一覧（`M-?`）、名前の変更（`M-x eglot-rename`）、補完
（`completion-at-point`）、整形（`M-x eglot-format-buffer`）が使えます。

`kirsch` が `PATH` にないときは、`eglot-server-programs` にフルパスを書きます。

```elisp
(with-eval-after-load 'eglot
  (add-to-list 'eglot-server-programs
               '(kirsch-mode "/home/you/.local/bin/kirsch" "lsp")))
```

## tree-sitter のパーサー

Emacs の treesit で使えるよう、パーサーは [editors/tree-sitter-kirsch](../tree-sitter-kirsch) に
あります。次のように書くと `M-x treesit-install-language-grammar RET kirsch` で入れられます
（treesit を使うメジャーモード `kirsch-ts-mode` はまだありません）。

```elisp
(add-to-list 'treesit-language-source-alist
             '(kirsch "https://github.com/K-SoftwareDeveloper/kirsch" "main"
                      "editors/tree-sitter-kirsch/src"))
```
