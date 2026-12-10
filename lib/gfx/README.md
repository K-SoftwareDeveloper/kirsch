# gfx（kirsch に同梱するライブラリ）

窓（GLFW）と、Vulkan での描画。`import gfx.glfw;` / `import gfx.vulkan;` と書けば、kirsch.toml に
書かなくても使える（docs/spec.md §11.4）。

| モジュール | 内容 |
|---|---|
| `gfx.glfw` | 安全な層: 窓・キーボード・マウス（src/glfw.ks） |
| `gfx.vulkan` | 安全な層: GPU・シェーダ・パイプライン・スワップチェーン・オフスクリーンの描画（src/vulkan.ks） |
| `gfx.raw.glfw` / `gfx.raw.vk` | 生の層: `kirsch bindgen` で生成した `extern cpp` の宣言（src/raw/。編集しない） |

安全な層は、生の層を unsafe の中で呼んで包む。使う人は unsafe を書かなくてよい。

## 使うもの

- GLFW 3.3 以上: システムのもの（`[system.dependencies]` の `glfw3`。pkg-config で探す）
- Vulkan のローダー: vcpkg の volk（`[cpp.dependencies]`）。実行時に libvulkan を読み込むので、
  Vulkan SDK は要らない。Vulkan のドライバは要る
- src/gfx_vulkan_glfw.h: volk と GLFW を正しい順に include し、`glfwCreateWindowSurface` を宣言する

## 生の層を作り直す

使う関数の一覧（bindgen/glfw.txt・bindgen/vk.txt）を書き換えてから:

```sh
lib/gfx/bindgen/generate.sh <kirsch> <Vulkan のヘッダのあるディレクトリ>
```

Vulkan のヘッダは、gfx を使うプロジェクトの `target/vcpkg_installed/x64-linux/include`（vcpkg の
vulkan-headers）を使う。一覧は GLFW 3.3 と Vulkan 1.0（と surface・swapchain の拡張）の範囲にして
いる（古い環境のヘッダでも生成し直せるように）。
