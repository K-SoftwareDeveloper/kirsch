-- kirx を Neovim（0.11 以降）で使うための設定の例。
--
-- init.lua に貼り付けるか、このファイルを `~/.config/nvim/plugin/kirx.lua` に置く。
-- 色付けには tree-sitter のパーサーとクエリが要る（README.md の「色付け」を参照）。

-- `.kirx` を kirx のファイルとして扱う
vim.filetype.add({ extension = { kirx = "kirx" } })

-- 言語サーバー（`kirx lsp`）。kirx が PATH にないときは cmd にフルパスを書く
vim.lsp.config("kirx", {
  cmd = { "kirx", "lsp" },
  filetypes = { "kirx" },
  root_markers = { "kirx.toml", ".git" },
})
vim.lsp.enable("kirx")

vim.api.nvim_create_autocmd("FileType", {
  pattern = "kirx",
  callback = function(args)
    -- コメントと字下げ（kirx fmt と同じ 4 文字の空白）
    vim.bo[args.buf].commentstring = "// %s"
    vim.bo[args.buf].expandtab = true
    vim.bo[args.buf].shiftwidth = 4
    vim.bo[args.buf].tabstop = 4
    -- tree-sitter のパーサーが入っていれば色を付ける（なければ何もしない）
    pcall(vim.treesitter.start, args.buf, "kirx")
  end,
})
