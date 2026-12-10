// モジュールの誤り
import geometry.vec;
import geometry.missing;                        // expect-error: E0013
import geometry.vec { Vec2, secret, nothing };  // expect-error: E0358
                                                // expect-error: E0300

void main() {
    int vec = 3;                                // expect-error: E0301
    println(vec.secret());                      // expect-error: E0358
    vec.Nope n;                                 // expect-error: E0302
}
