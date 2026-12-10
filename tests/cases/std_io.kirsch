// std.io
import std.io;

Result<string, string> roundtrip(string path) {
    io.write_file(path, "line 1\n")?;
    io.append_file(path, "line 2\n")?;
    return io.read_file(path);
}

void main() {
    print("a");
    print(1);
    println("b");                                   // expect: a1b
    string path = "kirsch_std_io_test.txt";
    match (roundtrip(path)) {
        Ok(text) => println(text.lines().join("|")), // expect: line 1|line 2
        Err(e) => println(e),
    }
    println(io.file_exists(path));                  // expect: true
    println(io.file_exists("no/such/file.txt"));    // expect: false
    match (io.read_file("no/such/file.txt")) {
        Ok(_) => println("ok"),
        Err(e) => println(e.starts_with("ファイルを開けない")), // expect: true
    }
    io.eprintln("to stderr");
}
