// `unique struct`（コピーできない値型。docs/spec.md §5.6）の C++ の部品。
#pragma once

#include <memory>
#include <utility>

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

// デストラクタを持つ unique struct の、値が生きている（リテラルで作り、所有権を移していない）印。
// 所有権を移すと、移した元は false になり、デストラクタの本体を実行しない。デフォルトで作った値
// （class のフィールドの、コンストラクタで値を入れるまでの仮の値など）も生きていない。
struct Live {
    bool alive = false;

    Live() = default;
    Live(const Live&) = delete;
    Live& operator=(const Live&) = delete;

    Live(Live&& other) noexcept : alive(std::exchange(other.alive, false)) {}

    Live& operator=(Live&& other) noexcept {
        alive = std::exchange(other.alive, false);
        return *this;
    }

    ~Live() = default;
};

// デストラクタを持つ unique struct のムーブ代入。古い値を壊して（デストラクタを呼んで）から、
// other の値を移す。
template <typename T>
void move_assign(T& self, T&& other) noexcept {
    if (&self != &other) {
        std::destroy_at(&self);
        std::construct_at(&self, std::move(other));
    }
}

} // namespace kirsch::rt
