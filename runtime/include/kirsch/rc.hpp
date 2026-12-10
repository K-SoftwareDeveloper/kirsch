// 参照型（class）の参照カウント（docs/spec.md §5.3、§5.7、§15）。
//
// - kirsch の class は Object を継承した C++ の struct になる。参照カウントはオブジェクトの中に
//   持つ（intrusive）。class は別のスレッドに渡せないので、カウントは非アトミック（§14.1）。
// - `shared class`（別のスレッドに渡せる class）も同じ Object と Rc を使うが、カウントは
//   アトミックに増減する（spec の `kirsch::Arc<T>` に当たる。Arc は Rc の別名）。生成コードは
//   shared class に `kirsch_shared` を置き、make<T> がそれを見てオブジェクトに印を付ける。
//   class と shared class が同じ interface の Rc で指されても、オブジェクトごとに決まった
//   やり方で数えるので正しく動く。shared class は弱い参照の対象にできない（意味解析で確かめる）。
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
// ## 循環参照のリークの報告（デバッグビルド）
//
// マクロ KIRSCH_LEAK_CHECK が 1 なら（定義されていなければ、NDEBUG がないとき）、make<T> で
// 作ったオブジェクトを型ごとに数え、プログラムが普通に終わる（main から戻る）ときにまだ残って
// いるものがあれば、標準エラー出力に警告を出す。kirsch にはグローバル変数がないので、main から
// 戻った後に残っているオブジェクトは、循環参照で解放されなかったもの。panic で終わるときと、
// 環境変数 KIRSCH_LEAK_CHECK=0 のときは報告しない。終了コードは変えない。
//
//   警告: プログラムの終了時に、解放されていないオブジェクトが 2 個ある（循環参照の可能性）
//     Node: 2 個
//     = help: 循環する参照の片方を `weak` にする
//
// 型の名前は、生成コードが class に置く `kirsch_type_name`。
//
// ランタイムは例外を使わない（-fno-exceptions でコンパイルできる）。
#pragma once

#include "kirsch/lang.hpp"

#include <atomic>
#include <concepts>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <optional>
#include <string_view>
#include <utility>

#ifndef KIRSCH_LEAK_CHECK
#if defined(NDEBUG)
#define KIRSCH_LEAK_CHECK 0
#else
#define KIRSCH_LEAK_CHECK 1
#endif
#endif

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

#if KIRSCH_LEAK_CHECK
// 型 1 つの、生きているオブジェクトの数。型ごとに 1 つ作り、リストにつなぐ。
// どのスレッドで作ったオブジェクトも数えるので、数はアトミック。
struct LeakCounter {
    std::string_view name;
    std::atomic<std::size_t> live = 0;
    LeakCounter* next = nullptr;
};

// leak_counters() のリストにつなぐときの排他。
inline std::mutex& leak_counters_mutex() noexcept {
    static std::mutex mutex;
    return mutex;
}

inline LeakCounter*& leak_counters() noexcept {
    static LeakCounter* head = nullptr;
    return head;
}

inline void write_count(std::size_t n) noexcept {
    std::fprintf(stderr, "%zu", n); // NOLINT(cppcoreguidelines-pro-type-vararg)
}

// プログラムの終了時（std::atexit）に呼ぶ。
inline void report_leaks() noexcept {
    const char* mode = std::getenv("KIRSCH_LEAK_CHECK"); // NOLINT(concurrency-mt-unsafe)
    if (mode != nullptr && std::string_view{mode} == "0") {
        return;
    }
    std::size_t total = 0;
    for (const LeakCounter* c = leak_counters(); c != nullptr; c = c->next) {
        total += c->live;
    }
    if (total == 0) {
        return;
    }
    std::fflush(stdout);
    std::fputs(
        KIRSCH_MSG("警告: プログラムの終了時に、解放されていないオブジェクトが ", "warning: "),
        stderr);
    write_count(total);
    std::fputs(
        KIRSCH_MSG(
            " 個ある（循環参照の可能性）\n",
            " object(s) were not freed when the program exited (possibly a reference cycle)\n"),
        stderr);
    for (const LeakCounter* c = leak_counters(); c != nullptr; c = c->next) {
        if (c->live == 0) {
            continue;
        }
        std::fputs("  ", stderr);
        std::fwrite(c->name.data(), 1, c->name.size(), stderr);
        std::fputs(": ", stderr);
        write_count(c->live);
        std::fputs(KIRSCH_MSG(" 個\n", "\n"), stderr);
    }
    std::fputs(
        KIRSCH_MSG("  = help: 循環する参照の片方を `weak` にする（環境変数 KIRSCH_LEAK_CHECK=0 で",
                   "  = help: make one side of the cycle `weak` (set KIRSCH_LEAK_CHECK=0 to ")
            KIRSCH_MSG("この報告を止める）\n", "silence this report)\n"),
        stderr);
    std::fflush(stderr);
}

// 型 T の数え役。最初に使うときにリストにつなぎ、報告を std::atexit に登録する。
template <class T>
LeakCounter& leak_counter() noexcept {
    static LeakCounter counter{
        .name = [] -> std::string_view {
            if constexpr (requires { T::kirsch_type_name; }) {
                return T::kirsch_type_name;
            } else {
                return KIRSCH_MSG("(名前のない型)", "(unnamed type)");
            }
        }(),
        .live = 0,
        .next = nullptr,
    };
    static const bool registered = [] {
        const std::scoped_lock lock{leak_counters_mutex()};
        if (leak_counters() == nullptr) {
            std::atexit(report_leaks);
        }
        counter.next = leak_counters();
        leak_counters() = &counter;
        return true;
    }();
    static_cast<void>(registered);
    return counter;
}
#endif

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
#if KIRSCH_LEAK_CHECK
        if (leak_ != nullptr) {
            leak_->live.fetch_sub(1, std::memory_order_relaxed);
        }
#endif
        if (weak_ != nullptr) {
            // 静的解析は参照カウントを追えず、二重解放と誤って判断する
            detail::release_box(weak_); // NOLINT(clang-analyzer-cplusplus.NewDelete)
        }
    }

    // 以下は Rc / Weak が使う。生成コードからは直接呼ばない。

    void rc_retain() const noexcept {
        if (shared_) {
            count_.fetch_add(1, std::memory_order_relaxed);
        } else {
            // 1 つのスレッドだけが使うので、読み書きを分けてよい（ロックの命令を使わない）
            count_.store(count_.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
        }
    }

    void rc_release() const noexcept {
        if (shared_) {
            if (count_.fetch_sub(1, std::memory_order_acq_rel) != 1) {
                return;
            }
        } else {
            const std::size_t n = count_.load(std::memory_order_relaxed) - 1;
            count_.store(n, std::memory_order_relaxed);
            if (n != 0) {
                return;
            }
        }
        if (weak_ != nullptr) {
            weak_->alive = false;
        }
        // デストラクタの中で `this` から Rc を作って手放しても、もう一度 0 にならないように
        count_.store(1, std::memory_order_relaxed);
        delete this; // NOLINT(cppcoreguidelines-owning-memory)
    }

    [[nodiscard]] std::size_t rc_count() const noexcept {
        return count_.load(std::memory_order_relaxed);
    }

    // make<T> が呼ぶ。参照カウントをアトミックに増減するようにする（shared class）。
    void rc_make_shared() noexcept { shared_ = true; }

    // shared class のオブジェクトなら true。
    [[nodiscard]] bool rc_is_shared() const noexcept { return shared_; }

    // 弱い参照の箱（なければ作る）。
    [[nodiscard]] detail::WeakBox* rc_weak_box() const {
        if (weak_ == nullptr) {
            weak_ = new detail::WeakBox{}; // NOLINT(cppcoreguidelines-owning-memory)
        }
        return weak_;
    }

#if KIRSCH_LEAK_CHECK
    // make<T> が呼ぶ。このオブジェクトを型の数え役に数える。
    void rc_track(detail::LeakCounter& counter) noexcept {
        leak_ = &counter;
        counter.live.fetch_add(1, std::memory_order_relaxed);
    }
#endif

private:
    mutable std::atomic<std::size_t> count_ = 1;
    mutable detail::WeakBox* weak_ = nullptr;
    bool shared_ = false;
#if KIRSCH_LEAK_CHECK
    detail::LeakCounter* leak_ = nullptr;
#endif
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
    T* object = new T(std::forward<Args>(args)...);
    if constexpr (requires { T::kirsch_shared; }) {
        object->rc_make_shared();
    }
#if KIRSCH_LEAK_CHECK
    object->rc_track(detail::leak_counter<T>());
#endif
    return Rc<T>{object, typename Rc<T>::Adopt{}};
}

// shared class の強い参照（spec §15 の Arc<T>）。Rc と同じもの。
template <class T>
using Arc = Rc<T>;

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
