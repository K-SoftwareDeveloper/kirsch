// C++ の関数をモジュールの中で宣言し、public にしてほかのモジュールから使う
import cpp "shout.hpp";

extern cpp {
    public string shout(string s);
    i32 shout_count();
}

public string loud(string s) => shout(s) + shout(s);

public i32 count() => shout_count();
