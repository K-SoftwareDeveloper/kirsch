// Vulkan で三角形を描く（同梱の gfx ライブラリ。docs/spec.md §11.4）。unsafe は書かない。
// シェーダは shaders/ の GLSL を SPIR-V にコンパイルしたもの（shaders/build.sh）。
// プロジェクトのディレクトリで `kirsch run` する。Esc か窓を閉じると終わる。
import gfx.glfw;
import gfx.vulkan;
import std.io;

vulkan.Shader load_shader(vulkan.Gpu gpu, string path) {
    List<u8> spirv = io.read_bytes(path).expect("cannot read {path} (run this from the project directory)");
    return gpu.create_shader(spirv).expect("cannot create the shader");
}

void main() {
    glfw.Glfw g = glfw.Glfw.init().expect("cannot initialize GLFW");
    // Vulkan で描く窓は、OpenGL の文脈を作らずに開く
    glfw.WindowOptions options = glfw.WindowOptions{api: glfw.ClientApi.None};
    glfw.Window w = g.open_window(800, 600, "triangle", options).expect("cannot open the window");
    vulkan.Gpu gpu = vulkan.Gpu.create_for_window(g, w, "triangle").expect("cannot use Vulkan");
    println("GPU: {gpu.device_name()}");

    vulkan.Shader vertex = load_shader(gpu, "shaders/triangle.vert.spv");
    vulkan.Shader fragment = load_shader(gpu, "shaders/triangle.frag.spv");
    vulkan.Swapchain swapchain = gpu.create_swapchain().expect("cannot create the swapchain");
    vulkan.Pipeline pipeline = swapchain.create_pipeline(vertex, fragment).expect("cannot create the pipeline");

    vulkan.Color background = vulkan.Color{0.08, 0.08, 0.12};
    while (!w.should_close()) {
        g.poll_events();
        if (w.is_key_down(glfw.Key.Escape)) {
            w.set_should_close(true);
        }
        swapchain.render(background, (vulkan.Frame frame) => frame.draw(pipeline, 3))
            .expect("drawing failed");
    }
}
