// 窓を開き、キーとマウスを読む（同梱の gfx ライブラリ。docs/spec.md §11.4）。
// Esc か窓を閉じると終わる。
import gfx.glfw;

void main() {
    glfw.Glfw g = glfw.Glfw.init().expect("GLFW を初期化できない");
    glfw.Window w = g.open_window(640, 480, "kirsch の窓").expect("窓を開けない");
    println("Esc で終わる。スペースを押すと、窓の大きさとカーソルの位置を表示する");
    bool was_down = false;
    while (!w.should_close()) {
        g.wait_events();
        if (w.is_key_down(glfw.Key.Escape)) {
            w.set_should_close(true);
        }
        bool down = w.is_key_down(glfw.Key.Space);
        if (down && !was_down) {
            (int, int) size = w.size();
            (f64, f64) cursor = w.cursor_pos();
            println("窓 {size.0}x{size.1}、カーソル ({cursor.0}, {cursor.1})");
        }
        was_down = down;
        if (w.is_mouse_down(glfw.MouseButton.Left)) {
            w.set_title("クリックしている");
        } else {
            w.set_title("kirsch の窓");
        }
    }
}
