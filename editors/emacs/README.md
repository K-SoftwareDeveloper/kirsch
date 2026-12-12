# kirx for Emacs

Emacs 29 以降で kirx を書くための設定です。[kirx-mode.el](kirx-mode.el) は、色付けと
字下げだけを持つ小さなメジャーモードで、言語の機能は Eglot（Emacs に組み込みの LSP クライアント）
から `kirx lsp` を使います。

## 入れ方

kirx-mode.el を `load-path` の通ったところに置き、`init.el` に次のように書きます。

```elisp
(require 'kirx-mode)
(add-hook 'kirx-mode-hook #'eglot-ensure)
```

`.kirx` を開くと `kirx lsp` が起動し、書き間違いの表示（Flymake）、ホバー（ElDoc）、
定義へ移動（`M-.`）、参照の一覧（`M-?`）、名前の変更（`M-x eglot-rename`）、補完
（`completion-at-point`）、整形（`M-x eglot-format-buffer`）が使えます。

`kirx` が `PATH` にないときは、`eglot-server-programs` にフルパスを書きます。

```elisp
(with-eval-after-load 'eglot
  (add-to-list 'eglot-server-programs
               '(kirx-mode "/home/you/.local/bin/kirx" "lsp")))
```

## tree-sitter のパーサー

Emacs の treesit で使えるよう、パーサーは [editors/tree-sitter-kirx](../tree-sitter-kirx) に
あります。次のように書くと `M-x treesit-install-language-grammar RET kirx` で入れられます
（treesit を使うメジャーモード `kirx-ts-mode` はまだありません）。

```elisp
(add-to-list 'treesit-language-source-alist
             '(kirx "https://github.com/K-SoftwareDeveloper/kirsch" "main"
                      "editors/tree-sitter-kirx/src"))
```
