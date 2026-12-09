// ランタイムの kirsch::rt::Rc / Weak のテスト。
#include "kirsch/rc.hpp"

#include <catch2/catch_test_macros.hpp>

#include <optional>
#include <string>
#include <utility>

using kirsch::rt::make;
using kirsch::rt::Object;
using kirsch::rt::Rc;
using kirsch::rt::Weak;

namespace {

struct Tracked : virtual Object {
    std::string* log;
    char name;

    Tracked(std::string* out, char id) : log(out), name(id) {}

    Tracked(const Tracked&) = delete;
    Tracked(Tracked&&) = delete;
    Tracked& operator=(const Tracked&) = delete;
    Tracked& operator=(Tracked&&) = delete;

    ~Tracked() override { *log += name; }
};

struct Base : virtual Object {
    virtual int value() const { return 1; }
};

struct Interface : virtual Object {
    [[nodiscard]] virtual int twice() const = 0;
};

struct Derived final : Base, Interface {
    int value() const override { return 2; }

    [[nodiscard]] int twice() const override { return value() * 2; }
};

// コンストラクタの中で this から Rc を作って手放す。
struct SelfReferencing : virtual Object {
    int seen = 0;

    SelfReferencing() {
        const Rc<SelfReferencing> self{this};
        seen = static_cast<int>(self->rc_count());
    }
};

// デストラクタの中で this から Rc を作り、自分への弱い参照を lock() する。
struct Resurrecting : virtual Object {
    std::optional<Weak<Resurrecting>> self;
    bool* locked;

    explicit Resurrecting(bool* out) : locked(out) {}

    Resurrecting(const Resurrecting&) = delete;
    Resurrecting(Resurrecting&&) = delete;
    Resurrecting& operator=(const Resurrecting&) = delete;
    Resurrecting& operator=(Resurrecting&&) = delete;

    ~Resurrecting() override {
        const Rc<Resurrecting> again{this};
        *locked = self.has_value() && self->lock().has_value();
    }
};

} // namespace

TEST_CASE("最後の Rc が消えるとデストラクタが走る", "[runtime][rc]") {
    std::string log;
    {
        const Rc<Tracked> a = make<Tracked>(&log, 'a');
        CHECK(a->rc_count() == 1);
        {
            const Rc<Tracked> b = a; // NOLINT(performance-unnecessary-copy-initialization)
            CHECK(a->rc_count() == 2);
            CHECK(b == a);
        }
        CHECK(a->rc_count() == 1);
        CHECK(log.empty());
    }
    CHECK(log == "a");
}

TEST_CASE("代入すると前の対象を手放す", "[runtime][rc]") {
    std::string log;
    Rc<Tracked> x = make<Tracked>(&log, 'x');
    x = make<Tracked>(&log, 'y');
    CHECK(log == "x");
    Rc<Tracked> z = std::move(x);
    CHECK(!x); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    CHECK(log == "x");
    const Rc<Tracked>& alias = z;
    z = alias; // 自己代入
    CHECK(log == "x");
    z = Rc<Tracked>{};
    CHECK(log == "xy");
}

TEST_CASE("派生クラスと interface の Rc に変換できる", "[runtime][rc]") {
    const Rc<Derived> d = make<Derived>();
    const Rc<Base> b = d;
    const Rc<Interface> i = d;
    CHECK(b->value() == 2);
    CHECK(i->twice() == 4);
    CHECK(d->rc_count() == 3);
    CHECK(b == i);
}

TEST_CASE("コンストラクタの中で this から Rc を作ってもオブジェクトは壊れない", "[runtime][rc]") {
    const Rc<SelfReferencing> s = make<SelfReferencing>();
    CHECK(s->seen == 2);
    CHECK(s->rc_count() == 1);
}

TEST_CASE("Weak は対象を生かしておかない", "[runtime][rc][weak]") {
    std::string log;
    Weak<Tracked> w;
    CHECK(!w.lock().has_value());
    {
        const Rc<Tracked> a = make<Tracked>(&log, 'a');
        w = a;
        CHECK(a->rc_count() == 1);
        const std::optional<Rc<Tracked>> locked = w.lock();
        REQUIRE(locked.has_value());
        CHECK((locked.has_value() && *locked == a));
        CHECK(a->rc_count() == 2);
    }
    CHECK(log == "a");
    CHECK(!w.lock().has_value());
    const Weak<Tracked> copy = w; // NOLINT(performance-unnecessary-copy-initialization)
    CHECK(!copy.lock().has_value());
}

TEST_CASE("Weak は optional の Rc と nullopt から作れる", "[runtime][rc][weak]") {
    std::string log;
    const std::optional<Rc<Tracked>> some = make<Tracked>(&log, 's');
    const Weak<Tracked> w = some;
    CHECK(w.lock().has_value());
    const std::optional<Rc<Tracked>> none;
    const Weak<Tracked> n = none;
    CHECK(!n.lock().has_value());
    const Weak<Tracked> null = std::nullopt;
    CHECK(!null.lock().has_value());
}

TEST_CASE("壊れ始めたオブジェクトは Weak から取り出せない", "[runtime][rc][weak]") {
    bool locked = true;
    {
        const Rc<Resurrecting> r = make<Resurrecting>(&locked);
        r->self = Weak<Resurrecting>{r};
    }
    CHECK(!locked);
}
