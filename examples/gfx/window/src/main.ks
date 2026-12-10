// 窓を開き、キーとマウスを読む（同梱の gfx ライブラリ。docs/spec.md §11.4）。
// 窓には OpenGL の文脈を作り、毎回背景を塗って swap_buffers で窓に出す。
// Esc か窓を閉じると終わる。
import gfx.glfw;

void main() {
    // 窓のシステムを選ぶときは platform を glfw.Platform.X11 / glfw.Platform.Wayland にする
    glfw.InitOptions init = glfw.InitOptions{platform: glfw.Platform.Any};
    glfw.Glfw g = glfw.Glfw.init(init).expect("cannot initialize GLFW");
    // api を glfw.ClientApi.None にすると OpenGL の文脈を作らない（Vulkan で描くとき）
    glfw.WindowOptions options = glfw.WindowOptions{api: glfw.ClientApi.OpenGL};
    glfw.Window w = g.open_window(640, 480, "kirsch window", options).expect("cannot open the window");
    println("Press Esc to quit. Press Space to show the window size and cursor position");
    bool was_down = false;
    while (!w.should_close()) {
        g.poll_events();
        if (w.is_key_down(glfw.Key.Escape)) {
            w.set_should_close(true);
        }
        bool down = w.is_key_down(glfw.Key.Space);
        if (down && !was_down) {
            (int, int) size = w.size();
            (f64, f64) cursor = w.cursor_pos();
            println("window {size.0}x{size.1}, cursor ({cursor.0}, {cursor.1})");
        }
        was_down = down;
        if (w.is_mouse_down(glfw.MouseButton.Left)) {
            w.set_title("clicking");
        } else {
            w.set_title("kirsch window");
        }
        // 描いて窓に出す（vsync なので、画面の更新に合わせて待つ）
        if (down) {
            w.clear(0.2, 0.3, 0.5);
        } else {
            w.clear(0.1, 0.1, 0.12);
        }
        w.swap_buffers();
    }
}
