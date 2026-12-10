// バイトの並びの読み書き（std.io）と時計（std.time）
import std.io;
import std.time;

void main() {
    List<u8> data = "héllo".bytes();
    println(data.len);                      // expect: 6
    io.write_bytes("kirsch-bytes-test.bin", data).unwrap();
    List<u8> back = io.read_bytes("kirsch-bytes-test.bin").unwrap();
    println(back.utf8() ?? "bad");          // expect: héllo
    List<u8> broken = [0xFF, 0xFE];
    println(broken.utf8() == null);         // expect: true
    println("ab".c_bytes().len);            // expect: 3

    f64 start = time.monotonic();
    time.sleep(0.01);
    println(time.monotonic() - start >= 0.01); // expect: true
    println(time.millis() > 0);             // expect: true
}
