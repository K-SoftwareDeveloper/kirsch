// enum のケースが持つ値を入れる箱 `Box<T>`（docs/spec.md §6.6）。
//
// - 値として自分の enum を含むケースの値（`enum Expr { Add(Expr l, Expr r) }` の l / r）は、
//   そのままでは大きさが決まらないので、ヒープに置いてポインタで持つ。
// - enum の値は書き換えられないので、箱をコピーしても中身は共有するだけでよい（値型として
//   振る舞う）。共有の数は std::shared_ptr の参照カウント。
// - T は箱を宣言する時点では不完全な型でよい（中身を作る・読むところで完全な型になる）。
#pragma once

#include <memory>
#include <utility>

namespace kirsch::rt {

template <typename T>
class Box {
public:
    // 中身のない箱。初期値のない変数（代入する前に読まないことは意味解析で確かめてある）の
    // ためだけに使う。
    Box() = default;

    explicit Box(T value) : ptr_(std::make_shared<const T>(std::move(value))) {}

    [[nodiscard]] const T& get() const noexcept { return *ptr_; }

private:
    std::shared_ptr<const T> ptr_;
};

} // namespace kirsch::rt
