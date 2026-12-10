/// gfx.glfw: 窓と入力（GLFW）。unsafe を書かずに使える層。
///
///     import gfx.glfw;
///
///     glfw.Glfw g = glfw.Glfw.init().expect("GLFW を初期化できない");
///     glfw.Window w = g.open_window(800, 600, "kirsch").expect("窓を開けない");
///     while (!w.should_close()) {
///         g.poll_events();
///         if (w.is_key_down(glfw.Key.Escape)) {
///             w.set_should_close(true);
///         }
///     }
///
/// Glfw を作ると GLFW を初期化し、Glfw とその窓がすべてなくなると終わる。窓は Vulkan で描く
/// ためのもの（OpenGL の文脈は作らない。gfx.vulkan）。生の層は gfx.raw.glfw。
import gfx.raw.glfw;

/// 窓の作り方。
public struct WindowOptions {
    /// 大きさを変えられるなら true。
    bool resizable = true;
    /// 作ったときに見えるなら true。
    bool visible = true;
}

/// キー（よく使うものだけ）。
public enum Key {
    Space,
    Escape,
    Enter,
    Tab,
    Backspace,
    Left,
    Right,
    Up,
    Down,
    LeftShift,
    LeftControl,
    A,
    D,
    S,
    W,
    Q,
    E,
    R,
    F,
    Num0,
    Num1,
    Num2,
    Num3,
    Num4,
    Num5,
    Num6,
    Num7,
    Num8,
    Num9,
}

/// マウスのボタン。
public enum MouseButton {
    Left,
    Right,
    Middle,
}

i32 flag(bool value) {
    if (value) {
        return 1;
    }
    return 0;
}

i32 key_code(Key key) {
    return match (key) {
        Key.Space => glfw.GLFW_KEY_SPACE,
        Key.Escape => glfw.GLFW_KEY_ESCAPE,
        Key.Enter => glfw.GLFW_KEY_ENTER,
        Key.Tab => glfw.GLFW_KEY_TAB,
        Key.Backspace => glfw.GLFW_KEY_BACKSPACE,
        Key.Left => glfw.GLFW_KEY_LEFT,
        Key.Right => glfw.GLFW_KEY_RIGHT,
        Key.Up => glfw.GLFW_KEY_UP,
        Key.Down => glfw.GLFW_KEY_DOWN,
        Key.LeftShift => glfw.GLFW_KEY_LEFT_SHIFT,
        Key.LeftControl => glfw.GLFW_KEY_LEFT_CONTROL,
        Key.A => glfw.GLFW_KEY_A,
        Key.D => glfw.GLFW_KEY_D,
        Key.S => glfw.GLFW_KEY_S,
        Key.W => glfw.GLFW_KEY_W,
        Key.Q => glfw.GLFW_KEY_Q,
        Key.E => glfw.GLFW_KEY_E,
        Key.R => glfw.GLFW_KEY_R,
        Key.F => glfw.GLFW_KEY_F,
        Key.Num0 => glfw.GLFW_KEY_0,
        Key.Num1 => glfw.GLFW_KEY_1,
        Key.Num2 => glfw.GLFW_KEY_2,
        Key.Num3 => glfw.GLFW_KEY_3,
        Key.Num4 => glfw.GLFW_KEY_4,
        Key.Num5 => glfw.GLFW_KEY_5,
        Key.Num6 => glfw.GLFW_KEY_6,
        Key.Num7 => glfw.GLFW_KEY_7,
        Key.Num8 => glfw.GLFW_KEY_8,
        Key.Num9 => glfw.GLFW_KEY_9,
    };
}

i32 button_code(MouseButton button) {
    return match (button) {
        MouseButton.Left => 0,
        MouseButton.Right => 1,
        MouseButton.Middle => 2,
    };
}

// GLFW の最後のエラーの説明（なければ what だけ）。
string last_error(string what) {
    *const u8 description = null;
    i32 code = 0;
    unsafe {
        code = glfw.glfwGetError(&description);
    }
    if (code == 0) {
        return what;
    }
    string detail = "";
    unsafe {
        detail = description.read_c_string();
    }
    return "{what}: {detail}";
}

/// GLFW を使っている間あるもの。窓はこれから作る。
public class Glfw {
    public static Result<Glfw, string> init() {
        i32 ok = 0;
        unsafe {
            ok = glfw.glfwInit();
        }
        if (ok != glfw.GLFW_TRUE) {
            return Err(last_error("GLFW を初期化できない（画面のない環境かもしれない）"));
        }
        return Ok(Glfw());
    }

    ~Glfw() {
        unsafe {
            glfw.glfwTerminate();
        }
    }

    /// 窓を開く（Vulkan で描くための窓）。
    public Result<Window, string> open_window(int width, int height, string title,
                                              WindowOptions options = WindowOptions{}) {
        *glfw.GLFWwindow handle = null;
        unsafe {
            glfw.glfwDefaultWindowHints();
            glfw.glfwWindowHint(glfw.GLFW_CLIENT_API, glfw.GLFW_NO_API);
            glfw.glfwWindowHint(glfw.GLFW_RESIZABLE, flag(options.resizable));
            glfw.glfwWindowHint(glfw.GLFW_VISIBLE, flag(options.visible));
            handle = glfw.glfwCreateWindow(width, height, title, null, null);
        }
        if (handle == null) {
            return Err(last_error("窓を開けない"));
        }
        return Ok(Window(this, handle));
    }

    /// 届いたイベント（キー・マウス・窓の操作）を処理する（待たない）。
    public void poll_events() const {
        unsafe {
            glfw.glfwPollEvents();
        }
    }

    /// イベントが届くまで待ってから処理する。
    public void wait_events() const {
        unsafe {
            glfw.glfwWaitEvents();
        }
    }

    /// 初期化してからの秒数。
    public f64 time() const {
        f64 t = 0.0;
        unsafe {
            t = glfw.glfwGetTime();
        }
        return t;
    }

    /// Vulkan で窓に描けるなら true。
    public bool vulkan_supported() const {
        i32 ok = 0;
        unsafe {
            ok = glfw.glfwVulkanSupported();
        }
        return ok == glfw.GLFW_TRUE;
    }

    /// 窓に描くために要る Vulkan のインスタンスの拡張の名前。
    public List<string> vulkan_extensions() const {
        List<string> names = [];
        u32 count = 0;
        unsafe {
            **const u8 list = glfw.glfwGetRequiredInstanceExtensions(&count);
            for (u32 i = 0; i < count; i++) {
                names.push((*(list + i)).read_c_string());
            }
        }
        return names;
    }
}

/// 窓。なくなると閉じる。
public class Window {
    Glfw glfw_context;
    *glfw.GLFWwindow handle;

    /// Glfw.open_window が作る。
    public Window(Glfw context, *glfw.GLFWwindow h) {
        glfw_context = context;
        handle = h;
    }

    ~Window() {
        unsafe {
            glfw.glfwDestroyWindow(handle);
        }
    }

    /// 閉じるように言われた（閉じるボタンなど）なら true。
    public bool should_close() const {
        i32 close = 0;
        unsafe {
            close = glfw.glfwWindowShouldClose(handle);
        }
        return close != 0;
    }

    public void set_should_close(bool value) {
        unsafe {
            glfw.glfwSetWindowShouldClose(handle, flag(value));
        }
    }

    public void set_title(string title) {
        unsafe {
            glfw.glfwSetWindowTitle(handle, title);
        }
    }

    public void show() {
        unsafe {
            glfw.glfwShowWindow(handle);
        }
    }

    /// 窓の大きさ（画面の座標）。
    public (int, int) size() const {
        i32 w = 0;
        i32 h = 0;
        unsafe {
            glfw.glfwGetWindowSize(handle, &w, &h);
        }
        return (w, h);
    }

    /// 描く面の大きさ（画素）。
    public (int, int) framebuffer_size() const {
        i32 w = 0;
        i32 h = 0;
        unsafe {
            glfw.glfwGetFramebufferSize(handle, &w, &h);
        }
        return (w, h);
    }

    /// キーが押されていれば true。
    public bool is_key_down(Key key) const {
        i32 state = 0;
        unsafe {
            state = glfw.glfwGetKey(handle, key_code(key));
        }
        return state == glfw.GLFW_PRESS;
    }

    /// マウスのボタンが押されていれば true。
    public bool is_mouse_down(MouseButton button) const {
        i32 state = 0;
        unsafe {
            state = glfw.glfwGetMouseButton(handle, button_code(button));
        }
        return state == glfw.GLFW_PRESS;
    }

    /// マウスの位置（窓の左上からの画面の座標）。
    public (f64, f64) cursor_pos() const {
        f64 x = 0.0;
        f64 y = 0.0;
        unsafe {
            glfw.glfwGetCursorPos(handle, &x, &y);
        }
        return (x, y);
    }

    /// 生の層の窓（gfx.vulkan が surface を作るのに使う）。
    public *glfw.GLFWwindow raw_handle() const => handle;
}
