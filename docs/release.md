# リリースの手順

リリースはメンテナが手で行う。タグを push すると外から見えるので、確認してから行う。

## 1. 準備（リリースのブランチで）

- [ ] `CMakeLists.txt` の `project(... VERSION x.y.z)` と `vcpkg.json` の `version-semver` を上げる
- [ ] `CHANGELOG.md` の「未リリース」を日付に書き換える
- [ ] ドキュメント（README、入門ガイド、言語リファレンス）が今の動作と合っているか見る

## 2. 確認

```sh
cmake --preset release && cmake --build --preset release && ctest --preset release
cmake --preset debug && cmake --build --preset debug && ctest --preset debug
CXX=g++ ctest --preset debug -L snapshot      # 別のコンパイラでもスナップショットを通す
kirx fmt --check $(git ls-files 'tests/cases/*.kirx' | grep -v error_)
```

- [ ] CI（GitHub Actions）がすべて通っている
- [ ] `cmake --install build/release --prefix /tmp/kirx-x.y.z` で入れた kirx で、入門ガイドの例が動く
- [ ] `editors/vscode/package.json` の `version` を上げ、`npm ci && npm run package` で `kirx.vsix` を作る。VS Code に入れて、色付け・波線・整形・ホバー・定義へ移動・参照・リネーム・補完・アウトラインを手で確かめる
- [ ] `editors/tree-sitter-kirx/package.json` と `tree-sitter.json` の `version` を上げる。構文を変えたなら、文法と `queries/`・`editors/helix/queries` を合わせてある

## 3. 公開

```sh
git tag -a vx.y.z -m "kirx vx.y.z"
git push origin vx.y.z
gh release create vx.y.z --title "kirx vx.y.z" --notes-file <CHANGELOG の該当部分> editors/vscode/kirx.vsix
```

- [ ] VS Code 拡張を Marketplace に公開する: Actions の「Publish VS Code extension」を、今のタグを選んで動かす（Secrets の `VSCE_PAT` が要る）
- [ ] マイルストーンを閉じる
