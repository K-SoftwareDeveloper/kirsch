// 同梱の gfx ライブラリ（gfx.vulkan）で、オフスクリーンに三角形を描いて画素を確かめる。
// 画面がなくても、ソフトウェアの Vulkan（lavapipe）で動く。
import gfx.vulkan;
import std.io;

vulkan.Shader load_shader(vulkan.Gpu gpu, string path) {
    return gpu.create_shader(io.read_bytes(path).unwrap()).unwrap();
}

// 画素 (x, y) の RGBA
string pixel(List<u8> pixels, int width, int x, int y) {
    int at = (y * width + x) * 4;
    return "{pixels[at]} {pixels[at + 1]} {pixels[at + 2]} {pixels[at + 3]}";
}

void main() {
    vulkan.Gpu gpu = vulkan.Gpu.create_headless("offscreen").expect("Vulkan を使えない");
    vulkan.Shader vertex = load_shader(gpu, "shaders/triangle.vert.spv");
    vulkan.Shader fragment = load_shader(gpu, "shaders/triangle.frag.spv");
    vulkan.RenderTarget target = gpu.create_render_target(64, 48).unwrap();
    vulkan.Pipeline pipeline = target.create_pipeline(vertex, fragment).unwrap();
    (u32, u32) size = target.size();
    println("{size.0}x{size.1}"); // expect: 64x48

    // 背景だけ
    target.render(vulkan.Color{0.0, 0.0, 1.0}, (vulkan.Frame frame) => {}).unwrap();
    List<u8> clear = target.read_pixels();
    println(clear.len);                 // expect: 12288
    println(pixel(clear, 64, 32, 24));  // expect: 0 0 255 255

    // 三角形（上が赤、右下が緑、左下が青の頂点）
    target.render(vulkan.Color{0.0, 0.0, 0.0}, (vulkan.Frame frame) => frame.draw(pipeline, 3))
        .unwrap();
    List<u8> drawn = target.read_pixels();
    println(pixel(drawn, 64, 0, 0));    // expect: 0 0 0 255
    println(pixel(drawn, 64, 63, 47));  // expect: 0 0 0 255
    // 頂点の近くは、その頂点の色が強い
    List<u8> top = [drawn[(13 * 64 + 32) * 4], drawn[(13 * 64 + 32) * 4 + 1]];
    println(top[0] > 200 && top[1] < 50);  // expect: true
    int lower_right = (33 * 64 + 42) * 4;
    println(drawn[lower_right + 1] > 128); // expect: true
    int lower_left = (33 * 64 + 21) * 4;
    println(drawn[lower_left + 2] > 128);  // expect: true
}
