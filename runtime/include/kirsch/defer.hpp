#pragma once
// `defer` の実装。スコープを抜けるときに、デストラクタで本体（ラムダ式）を実行する。
// 同じスコープの Defer は C++ の規則どおり後に作ったものから壊れるので、kirsch の `defer` も
// 後に書いたものから実行する。

#include <utility>

namespace kirsch::rt {

template <class F>
class Defer {
public:
    explicit Defer(F body) : body_(std::move(body)) {}

    Defer(const Defer&) = delete;
    Defer(Defer&&) = delete;
    Defer& operator=(const Defer&) = delete;
    Defer& operator=(Defer&&) = delete;

    ~Defer() { body_(); }

private:
    F body_;
};

} // namespace kirsch::rt
