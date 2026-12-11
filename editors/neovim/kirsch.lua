-- kirsch を Neovim（0.11 以降）で使うための設定の例。
--
-- init.lua に貼り付けるか、このファイルを `~/.config/nvim/plugin/kirsch.lua` に置く。
-- 色付けには tree-sitter のパーサーとクエリが要る（README.md の「色付け」を参照）。

-- `.kirsch` を kirsch のファイルとして扱う
vim.filetype.add({ extension = { kirsch = "kirsch" } })

-- 言語サーバー（`kirsch lsp`）。kirsch が PATH にないときは cmd にフルパスを書く
vim.lsp.config("kirsch", {
  cmd = { "kirsch", "lsp" },
  filetypes = { "kirsch" },
  root_markers = { "kirsch.toml", ".git" },
})
vim.lsp.enable("kirsch")

vim.api.nvim_create_autocmd("FileType", {
  pattern = "kirsch",
  callback = function(args)
    -- コメントと字下げ（kirsch fmt と同じ 4 文字の空白）
    vim.bo[args.buf].commentstring = "// %s"
    vim.bo[args.buf].expandtab = true
    vim.bo[args.buf].shiftwidth = 4
    vim.bo[args.buf].tabstop = 4
    -- tree-sitter のパーサーが入っていれば色を付ける（なければ何もしない）
    pcall(vim.treesitter.start, args.buf, "kirsch")
  end,
})
