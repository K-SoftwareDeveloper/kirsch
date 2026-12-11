# gfx（kirsch に同梱するライブラリ）

窓（GLFW）と、Vulkan での描画。`import gfx.glfw;` / `import gfx.vulkan;` と書けば、kirsch.toml に
書かなくても使える（docs/spec.md §11.4）。

| モジュール | 内容 |
|---|---|
| `gfx.glfw` | 安全な層: 窓・キーボード・マウス（src/glfw.kirsch） |
| `gfx.vulkan` | 安全な層: GPU・シェーダ・パイプライン・スワップチェーン・オフスクリーンの描画（src/vulkan.kirsch） |
| `gfx.raw.glfw` / `gfx.raw.vk` | 生の層: `kirsch bindgen` で生成した `extern cpp` の宣言（src/raw/。編集しない） |

`gfx.raw.vk` は、Vulkan の仕様の XML（vk.xml）の情報も使って生成している（docs/spec.md §9.5）:

```cpp
unsafe {
    // sType は書かなくてよい（決まった値がデフォルト値になっている）
    vk.VkInstanceCreateInfo info = vk.VkInstanceCreateInfo{pApplicationInfo: &app};
    vk.vkCreateInstance(&info, null, &instance);
    // 2 回呼んで List を返す関数（Err は VkResult）
    List<*vk.VkPhysicalDevice_T> devices = vk.vkEnumeratePhysicalDevicesList(instance).unwrap();
    // 末尾の pAllocator は省ける
    vk.vkDestroyInstance(instance);
}
```

安全な層は、生の層を unsafe の中で呼んで包む。使う人は unsafe を書かなくてよい。

## 窓と描画の文脈

`gfx.glfw` の窓は、ふつうは OpenGL の文脈を作り、窓を開いたときに今の文脈にする
（glfwMakeContextCurrent）。ループの最後で `swap_buffers()`（glfwSwapBuffers）を呼ぶと、描いた
ものが窓に出る。

```cpp
glfw.Glfw g = glfw.Glfw.init().expect("GLFW");
glfw.Window w = g.open_window(640, 480, "kirsch").expect("窓");
while (!w.should_close()) {
    g.poll_events();
    w.clear(0.1, 0.1, 0.12);
    w.swap_buffers();
}
```

| 設定 | 内容 |
|---|---|
| `WindowOptions.api` | `ClientApi.OpenGL`（既定）/ `OpenGLES` / `None`（GLFW_CLIENT_API）。`None` は文脈を作らない（`swap_buffers`・`clear` は何もしない）。Vulkan で描く窓は `None` にする |
| `WindowOptions.context_major` / `context_minor` / `core_profile` | 文脈のバージョンと core プロファイル（0 なら GLFW に任せる） |
| `WindowOptions.vsync` | `swap_buffers` で画面の更新を待つ（glfwSwapInterval(1)。既定は true） |
| `InitOptions.platform` | 窓のシステム: `Platform.Any`（既定）/ `X11` / `Wayland`（GLFW 3.4 以上） |

Wayland では、一度も描いていない窓は画面に出ない。文脈なしで開き、何も描かない窓は見えないので、
OpenGL の文脈を作って `swap_buffers` するか、X11（XWayland）を選ぶ。

`clear` の glClearColor・glClear は glfwGetProcAddress で読み込む（src/gfx_glfw.h。libGL は
リンクしない）。ほかの OpenGL の関数を使うときは、自分で読み込む。

## 使うもの

- GLFW 3.3 以上: システムのもの（`[system.dependencies]` の `glfw3`。pkg-config で探す）
- Vulkan のローダー: vcpkg の volk（`[cpp.dependencies]`）。実行時に libvulkan を読み込むので、
  Vulkan SDK は要らない。Vulkan のドライバは要る

OS ごとに入れるもの:

| OS | 入れるもの |
| --- | --- |
| Linux（Debian / Ubuntu） | `libglfw3-dev`・`libvulkan1`・GPU の Vulkan のドライバ（`mesa-vulkan-drivers` など） |
| macOS（Homebrew） | `glfw`・`vulkan-loader`・`molten-vk`（Vulkan を Metal の上で動かす） |
| Windows（MSYS2 の UCRT64） | `mingw-w64-ucrt-x86_64-glfw`・`mingw-w64-ucrt-x86_64-vulkan-loader`。ドライバは GPU のもの |

macOS の MoltenVK は Vulkan の一部だけを持つ（portability）。`gfx.vulkan` は、そのための拡張
（`VK_KHR_portability_enumeration`・`VK_KHR_portability_subset`）があれば自分で有効にする。
- src/gfx_vulkan_loader.h: libvulkan の読み込み（macOS では Homebrew の libvulkan / MoltenVK も探し、
  GLFW 3.4 以上なら GLFW にも渡す）と、拡張があるかどうかを調べる関数
- src/gfx_vulkan_glfw.h: volk と GLFW を正しい順に include し、`glfwCreateWindowSurface` を宣言する
- src/gfx_glfw.h: GLFW のバージョンの違い（窓のシステムの選択は 3.4 から）と、`clear` の OpenGL の関数の読み込み

## 生の層を作り直す

使う関数の一覧（bindgen/glfw.txt・bindgen/vk.txt）を書き換えてから:

```sh
lib/gfx/bindgen/generate.sh <kirsch> <Vulkan のヘッダのあるディレクトリ>
```

Vulkan のヘッダは、gfx を使うプロジェクトの `target/vcpkg_installed/x64-linux/include`（vcpkg の
vulkan-headers）を使う。vk.xml は同じ vulkan-headers の `share/vulkan/registry/vk.xml` を使う。一覧は GLFW 3.3 と Vulkan 1.0（と surface・swapchain の拡張）の範囲にして
いる（古い環境のヘッダでも生成し直せるように）。

## ライセンス

gfx は kirsch と同じ MIT / Apache-2.0。生の層（src/raw/）は GLFW（zlib）と Vulkan-Headers
（Apache-2.0 または MIT）のヘッダから生成している。使っている他のソフトウェアとそのライセンスの
文面は [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) にまとめた。gfx を使った実行ファイルを配るときは、
これも一緒に付けてほしい。
