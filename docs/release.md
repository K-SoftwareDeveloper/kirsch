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
kirsch fmt --check $(git ls-files 'tests/cases/*.kirsch' | grep -v error_)
```

- [ ] CI（GitHub Actions）がすべて通っている
- [ ] `cmake --install build/release --prefix /tmp/kirsch-x.y.z` で入れた kirsch で、入門ガイドの例が動く
- [ ] `editors/vscode/package.json` の `version` を上げ、`npm ci && npm run package` で `kirsch.vsix` を作る。VS Code に入れて、色付け・波線・整形・ホバーを手で確かめる

## 3. 公開

```sh
git tag -a vx.y.z -m "kirsch vx.y.z"
git push origin vx.y.z
gh release create vx.y.z --title "kirsch vx.y.z" --notes-file <CHANGELOG の該当部分> editors/vscode/kirsch.vsix
```

- [ ] マイルストーンを閉じる
