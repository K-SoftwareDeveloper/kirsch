// `unique struct`（コピーできない値型。docs/spec.md §5.6）の C++ の部品。
#pragma once

namespace kirsch::rt {

// unique struct の最後のメンバに置いて、struct をコピーできなくする（ムーブはできる）。
// メンバを持たないので大きさは増えない（[[no_unique_address]] と合わせて使う）。
// struct の集成体初期化（`T{.m_x = ...}`）はそのまま使える。
struct NoCopy {
    NoCopy() = default;
    NoCopy(const NoCopy&) = delete;
    NoCopy& operator=(const NoCopy&) = delete;
    NoCopy(NoCopy&&) noexcept = default;
    NoCopy& operator=(NoCopy&&) noexcept = default;
    ~NoCopy() = default;
};

} // namespace kirsch::rt
