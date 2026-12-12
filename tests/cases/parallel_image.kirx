// 画像処理風の重い計算を par_map で並列化する（docs/spec.md §14.3）。
// 結果が逐次版（map）と同じことを確かめる。速さの比べ方は docs/guide/getting-started.md の 15 節
struct Size {
    int width;
    int height;
}

// マンデルブロ集合の 1 画素（発散するまでの回数）
int mandelbrot(Size size, int index) {
    f64 cx = f64(index % size.width) / f64(size.width) * 3.0 - 2.0;
    f64 cy = f64(index / size.width) / f64(size.height) * 2.0 - 1.0;
    f64 x = 0.0;
    f64 y = 0.0;
    int n = 0;
    while (n < 200 && x * x + y * y <= 4.0) {
        f64 t = x * x - y * y + cx;
        y = 2.0 * x * y + cy;
        x = t;
        n++;
    }
    return n;
}

// 3x3 のぼかし（周りの画素の平均。端は内側の画素だけで平均する）
int blur(List<int> image, Size size, int index) {
    int px = index % size.width;
    int py = index / size.width;
    int total = 0;
    int count = 0;
    for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
            int x = px + dx;
            int y = py + dy;
            if (x >= 0 && x < size.width && y >= 0 && y < size.height) {
                total += image[y * size.width + x];
                count++;
            }
        }
    }
    return total / count;
}

int checksum(List<int> image) => image.reduce(0, (int acc, int v) => (acc * 31 + v) % 1000003);

void main() {
    Size size = Size{160, 90};
    List<int> indices = [];
    for (int i = 0; i < size.width * size.height; i++) {
        indices.push(i);
    }

    List<int> image = indices.par_map((int i) => mandelbrot(size, i));
    List<int> blurred = indices.par_map((int i) => blur(image, size, i));

    // 逐次版と同じ結果になる
    List<int> image_seq = indices.map((int i) => mandelbrot(size, i));
    List<int> blurred_seq = indices.map((int i) => blur(image_seq, size, i));
    println(checksum(image) == checksum(image_seq));     // expect: true
    println(checksum(blurred) == checksum(blurred_seq)); // expect: true

    // 明るい画素（集合の中）の数
    println(image.par_filter((int v) => v == 200).len > 0); // expect: true
    println(blurred.len);                    // expect: 14400
}
