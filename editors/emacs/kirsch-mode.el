;;; kirsch-mode.el --- kirsch を書くためのメジャーモード -*- lexical-binding: t; -*-

;; SPDX-License-Identifier: MIT OR Apache-2.0

;;; Commentary:

;; `.kirsch' のファイルのための小さなメジャーモード。コメント・文字列・キーワードの色付けと、
;; Eglot で `kirsch lsp' を使う設定をする。補完・定義へ移動・リネーム・整形などは Eglot
;; （言語サーバー）が受け持つ。
;;
;; 使い方は README.md を参照。

;;; Code:

(defgroup kirsch nil
  "The kirsch programming language."
  :group 'languages)

(defcustom kirsch-indent-offset 4
  "字下げの幅（kirsch fmt と同じ 4）。"
  :type 'integer
  :group 'kirsch)

(defconst kirsch-keywords
  '("auto" "break" "case" "class" "const" "continue" "default" "defer" "else" "enum"
    "escaping" "extern" "fn" "for" "if" "import" "in" "interface" "match" "override"
    "panic" "private" "protected" "public" "ref" "return" "self" "shared" "static"
    "struct" "super" "this" "unique" "unsafe" "virtual" "weak" "while" "operator")
  "kirsch の予約語。")

(defconst kirsch-builtin-types
  '("void" "bool" "char" "string" "int" "uint" "float" "double"
    "i8" "i16" "i32" "i64" "isize" "u8" "u16" "u32" "u64" "usize" "f32" "f64"
    "List" "Map" "Set" "Result" "Mutex" "Atomic" "Channel")
  "kirsch の組み込みの型。")

(defconst kirsch-font-lock-keywords
  `((,(regexp-opt kirsch-keywords 'symbols) . font-lock-keyword-face)
    (,(regexp-opt kirsch-builtin-types 'symbols) . font-lock-type-face)
    (,(regexp-opt '("true" "false" "null") 'symbols) . font-lock-constant-face)
    ("\\_<\\(?:struct\\|class\\|interface\\|enum\\)\\s-+\\([A-Za-z_][A-Za-z0-9_]*\\)"
     1 font-lock-type-face)
    ("\\_<\\([A-Za-z_][A-Za-z0-9_]*\\)\\s-*(" 1 font-lock-function-name-face)
    ("\\_<[A-Z][A-Za-z0-9_]*\\_>" . font-lock-type-face))
  "kirsch の色付けの規則。")

(defvar kirsch-mode-syntax-table
  (let ((table (make-syntax-table)))
    ;; `//' の行コメントと、入れ子にできる `/* ... */'
    (modify-syntax-entry ?/ ". 124b" table)
    (modify-syntax-entry ?* ". 23n" table)
    (modify-syntax-entry ?\n "> b" table)
    (modify-syntax-entry ?_ "_" table)
    (modify-syntax-entry ?\' "\"" table)
    table)
  "kirsch-mode の構文表。")

(defun kirsch-indent-line ()
  "今の行を、括弧の深さに合わせて字下げする。"
  (interactive)
  (let* ((depth (save-excursion
                  (back-to-indentation)
                  (car (syntax-ppss))))
         (closing (save-excursion
                    (back-to-indentation)
                    (looking-at-p "[]})]")))
         (column (* kirsch-indent-offset (max 0 (if closing (1- depth) depth)))))
    (if (<= (current-column) (current-indentation))
        (indent-line-to column)
      (save-excursion (indent-line-to column)))))

;;;###autoload
(define-derived-mode kirsch-mode prog-mode "kirsch"
  "kirsch を書くためのメジャーモード。"
  :syntax-table kirsch-mode-syntax-table
  (setq-local comment-start "// ")
  (setq-local comment-end "")
  (setq-local comment-start-skip "//+\\s-*")
  (setq-local indent-line-function #'kirsch-indent-line)
  (setq-local indent-tabs-mode nil)
  (setq-local font-lock-defaults '(kirsch-font-lock-keywords)))

;;;###autoload
(add-to-list 'auto-mode-alist '("\\.kirsch\\'" . kirsch-mode))

(with-eval-after-load 'eglot
  (add-to-list 'eglot-server-programs '(kirsch-mode "kirsch" "lsp")))

(provide 'kirsch-mode)

;;; kirsch-mode.el ends here
