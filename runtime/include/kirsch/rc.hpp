// 参照型（class）の参照カウント（docs/spec.md §5.3、§5.7、§15）。
//
// - kirsch の class は Object を継承した C++ の struct になる。参照カウントはオブジェクトの中に
//   持つ（intrusive）。class は別のスレッドに渡せないので、カウントは非アトミック（§14.1）。
// - Rc<T> は強い参照。最後の Rc が消えた瞬間にデストラクタが走り、メモリを解放する。
// - Weak<T> は弱い参照（`weak T?`）。対象を生かしておかない。対象が壊れると lock() が
//   nullopt を返す。
//
// オブジェクトは make<T>(...) で作る。参照カウントは 1 から始まり、make が返す Rc がそれを
// 引き取る。そのため、コンストラクタの中で `this` から Rc を作って手放しても、オブジェクトは
// 壊れない。
//
// 弱い参照は、オブジェクトとは別に置く小さな箱（WeakBox）を指す。箱は最初に Weak を作ったときに
// 用意し、オブジェクトと Weak の数を数える。オブジェクトが壊れ始めると箱に印を付けるので、
// デストラクタの中から lock() しても、壊れかけのオブジェクトは取り出せない。
//
// Object は仮想継承する（`struct t_A : virtual Object`）。interface を複数実装した class でも
// 参照カウントが 1 つになるように。
//
// ランタイムは例外を使わない（-fno-exceptions でコンパイルできる）。
#pragma once

#include <concepts>
#include <cstddef>
#include <optional>
#include <utility>

namespace kirsch::rt {

namespace detail {

// 弱い参照が指す箱。
struct WeakBox {
    // 対象のオブジェクトがまだ壊れ始めていなければ true。
    bool alive = true;
    // 箱を指しているもの（対象のオブジェクトと、Weak）の数。
    std::size_t count = 1;
};

inline void release_box(WeakBox* box) noexcept {
    if (--box->count == 0) {
        delete box; // NOLINT(cppcoreguidelines-owning-memory)
    }
}

} // namespace detail

// 参照型のオブジェクトの基底。コピーもムーブもしない（同じオブジェクトを Rc で共有する）。
class Object {
public:
    Object() = default;
    Object(const Object&) = delete;
    Object(Object&&) = delete;
    Object& operator=(const Object&) = delete;
    Object& operator=(Object&&) = delete;

    virtual ~Object() {
        if (weak_ != nullptr) {
            // 静的解析は参照カウントを追えず、二重解放と誤って判断する
            detail::release_box(weak_); // NOLINT(clang-analyzer-cplusplus.NewDelete)
        }
    }

    // 以下は Rc / Weak が使う。生成コードからは直接呼ばない。

    void rc_retain() const noexcept { ++count_; }

    void rc_release() const noexcept {
        if (--count_ != 0) {
            return;
        }
        if (weak_ != nullptr) {
            weak_->alive = false;
        }
        // デストラクタの中で `this` から Rc を作って手放しても、もう一度 0 にならないように
        count_ = 1;
        delete this; // NOLINT(cppcoreguidelines-owning-memory)
    }

    [[nodiscard]] std::size_t rc_count() const noexcept { return count_; }

    // 弱い参照の箱（なければ作る）。
    [[nodiscard]] detail::WeakBox* rc_weak_box() const {
        if (weak_ == nullptr) {
            weak_ = new detail::WeakBox{}; // NOLINT(cppcoreguidelines-owning-memory)
        }
        return weak_;
    }

private:
    mutable std::size_t count_ = 1;
    mutable detail::WeakBox* weak_ = nullptr;
};

template <class T>
class Rc;

template <class T, class... Args>
Rc<T> make(Args&&... args);

// 強い参照。kirsch の参照型の値。
//
// 空の Rc（デフォルト構築）は、生成コードでフィールドや変数の場所を先に用意するためだけに使う。
// kirsch のプログラムから空の Rc を読むことはない（意味解析で確かめる）。
template <class T>
class Rc {
public:
    Rc() = default;

    // 既にあるオブジェクト（`this`）を指す Rc。参照カウントを増やす。
    explicit Rc(T* object) noexcept : ptr_(object) {
        if (ptr_ != nullptr) {
            ptr_->rc_retain();
        }
    }

    Rc(const Rc& other) noexcept : Rc(other.ptr_) {}

    Rc(Rc&& other) noexcept : ptr_(std::exchange(other.ptr_, nullptr)) {}

    // 派生クラス・実装した interface の Rc への変換。
    template <class U>
        requires std::convertible_to<U*, T*>
    // NOLINTNEXTLINE(cppcoreguidelines-explicit-constructor,misc-explicit-constructor)
    Rc(const Rc<U>& other) noexcept : Rc(static_cast<T*>(other.get())) {}

    template <class U>
        requires std::convertible_to<U*, T*>
    // NOLINTNEXTLINE(cppcoreguidelines-explicit-constructor,misc-explicit-constructor)
    // NOLINTNEXTLINE(cppcoreguidelines-rvalue-reference-param-not-moved,cppcoreguidelines-explicit-constructor,misc-explicit-constructor)
    Rc(Rc<U>&& other) noexcept : ptr_(static_cast<T*>(other.release())) {}

    // 自己代入でも、先にコピーを作るので正しく動く
    // NOLINTNEXTLINE(bugprone-unhandled-self-assignment)
    Rc& operator=(const Rc& other) noexcept {
        Rc{other}.swap(*this);
        return *this;
    }

    Rc& operator=(Rc&& other) noexcept {
        Rc{std::move(other)}.swap(*this);
        return *this;
    }

    ~Rc() {
        if (ptr_ != nullptr) {
            ptr_->rc_release();
        }
    }

    [[nodiscard]] T* get() const noexcept { return ptr_; }

    T* operator->() const noexcept { return ptr_; }

    T& operator*() const noexcept { return *ptr_; }

    explicit operator bool() const noexcept { return ptr_ != nullptr; }

    void swap(Rc& other) noexcept { std::swap(ptr_, other.ptr_); }

    // 持っている参照を手放して、ポインタを返す（参照カウントは減らさない）。
    [[nodiscard]] T* release() noexcept { return std::exchange(ptr_, nullptr); }

    // 同じオブジェクトを指していれば等しい。
    template <class U>
    friend bool operator==(const Rc& a, const Rc<U>& b) noexcept {
        return static_cast<const Object*>(a.get()) == static_cast<const Object*>(b.get());
    }

private:
    T* ptr_ = nullptr;

    struct Adopt {};

    // make() が作ったオブジェクトの、最初の参照を引き取る。
    Rc(T* object, Adopt /*tag*/) noexcept : ptr_(object) {}

    template <class U, class... Args>
    friend Rc<U> make(Args&&... args);
};

// T のオブジェクトを作り、それを指す Rc を返す。
template <class T, class... Args>
Rc<T> make(Args&&... args) {
    return Rc<T>{new T(std::forward<Args>(args)...), typename Rc<T>::Adopt{}};
}

// 弱い参照（`weak T?`）。空（null）のこともある。
template <class T>
class Weak {
public:
    Weak() = default;

    // NOLINTNEXTLINE(cppcoreguidelines-explicit-constructor,misc-explicit-constructor)
    Weak(std::nullopt_t /*null*/) noexcept {}

    template <class U>
        requires std::convertible_to<U*, T*>
    // NOLINTNEXTLINE(cppcoreguidelines-explicit-constructor,misc-explicit-constructor)
    Weak(const Rc<U>& target) : ptr_(static_cast<T*>(target.get())) {
        if (ptr_ != nullptr) {
            box_ = ptr_->rc_weak_box();
            ++box_->count;
        }
    }

    template <class U>
        requires std::convertible_to<U*, T*>
    // NOLINTNEXTLINE(cppcoreguidelines-explicit-constructor,misc-explicit-constructor)
    Weak(const std::optional<Rc<U>>& target) : Weak(target ? Weak{*target} : Weak{}) {}

    Weak(const Weak& other) noexcept : ptr_(other.ptr_), box_(other.box_) {
        if (box_ != nullptr) {
            ++box_->count;
        }
    }

    Weak(Weak&& other) noexcept
        : ptr_(std::exchange(other.ptr_, nullptr)), box_(std::exchange(other.box_, nullptr)) {}

    Weak& operator=(const Weak& other) noexcept {
        Weak{other}.swap(*this);
        return *this;
    }

    Weak& operator=(Weak&& other) noexcept {
        Weak{std::move(other)}.swap(*this);
        return *this;
    }

    ~Weak() {
        if (box_ != nullptr) {
            detail::release_box(box_);
        }
    }

    // 対象がまだ生きていれば、それを指す Rc。壊れていれば（空なら）nullopt。
    [[nodiscard]] std::optional<Rc<T>> lock() const {
        if (box_ == nullptr || !box_->alive) {
            return std::nullopt;
        }
        return Rc<T>{ptr_};
    }

    void swap(Weak& other) noexcept {
        std::swap(ptr_, other.ptr_);
        std::swap(box_, other.box_);
    }

private:
    T* ptr_ = nullptr;
    detail::WeakBox* box_ = nullptr;
};

} // namespace kirsch::rt
