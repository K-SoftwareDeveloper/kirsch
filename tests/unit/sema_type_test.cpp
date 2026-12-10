#include "lexer/literal.hpp"
#include "sema/type.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <limits>

using kirsch::lexer::NumericSuffix;
using kirsch::sema::builtin_type;
using kirsch::sema::integer_fits;
using kirsch::sema::integer_type_of_suffix;
using kirsch::sema::is_unsupported_builtin_type_name;
using kirsch::sema::Type;
using kirsch::sema::TypeKind;

TEST_CASE("組み込み型の名前と別名", "[sema][type]") {
    CHECK(builtin_type("int") == Type{TypeKind::I32});
    CHECK(builtin_type("uint") == Type{TypeKind::U32});
    CHECK(builtin_type("i64") == Type{TypeKind::I64});
    CHECK(builtin_type("usize") == Type{TypeKind::USize});
    CHECK(builtin_type("bool") == Type{TypeKind::Bool});
    CHECK(builtin_type("void") == Type{TypeKind::Void});
    CHECK(builtin_type("f64") == Type{TypeKind::F64});
    CHECK(builtin_type("double") == Type{TypeKind::F64});
    CHECK(builtin_type("float") == Type{TypeKind::F32});
    CHECK(builtin_type("char") == Type{TypeKind::Char});
    CHECK_FALSE(builtin_type("Int").has_value());
    CHECK(builtin_type("string") == Type{TypeKind::String});

    CHECK_FALSE(is_unsupported_builtin_type_name("Mutex")); // M9 で使えるようになった
    CHECK_FALSE(is_unsupported_builtin_type_name("Map"));
    CHECK_FALSE(is_unsupported_builtin_type_name("f64"));
    CHECK_FALSE(is_unsupported_builtin_type_name("int"));
    CHECK_FALSE(is_unsupported_builtin_type_name("Foo"));
}

TEST_CASE("型の名前は別名を使わない", "[sema][type]") {
    CHECK(builtin_type("int").value_or(TypeKind::Error).name() == "i32");
    CHECK(Type{TypeKind::ISize}.name() == "isize");
    CHECK(Type{TypeKind::String}.name() == "string");
}

TEST_CASE("整数型の性質", "[sema][type]") {
    CHECK(Type{TypeKind::I8}.is_signed_integer());
    CHECK_FALSE(Type{TypeKind::I8}.is_unsigned_integer());
    CHECK(Type{TypeKind::U64}.is_unsigned_integer());
    CHECK_FALSE(Type{TypeKind::Bool}.is_integer());
    CHECK_FALSE(Type{TypeKind::String}.is_integer());

    CHECK(Type{TypeKind::I8}.bit_width() == 8);
    CHECK(Type{TypeKind::USize}.bit_width() == 64);
    CHECK(Type{TypeKind::Bool}.bit_width() == 0);

    CHECK(Type{TypeKind::I8}.max_value() == 127);
    CHECK(Type{TypeKind::U8}.max_value() == 255);
    CHECK(Type{TypeKind::I32}.max_value() == 2'147'483'647);
    CHECK(Type{TypeKind::I64}.max_value() ==
          static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()));
    CHECK(Type{TypeKind::U64}.max_value() == std::numeric_limits<std::uint64_t>::max());
}

TEST_CASE("サフィックスの型", "[sema][type]") {
    CHECK(integer_type_of_suffix(NumericSuffix::U8) == Type{TypeKind::U8});
    CHECK(integer_type_of_suffix(NumericSuffix::ISize) == Type{TypeKind::ISize});
    CHECK_FALSE(integer_type_of_suffix(NumericSuffix::None).has_value());
    CHECK_FALSE(integer_type_of_suffix(NumericSuffix::F64).has_value());
}

TEST_CASE("整数リテラルが型に収まるか", "[sema][type]") {
    const Type i8{TypeKind::I8};
    const Type u8{TypeKind::U8};
    const Type i64{TypeKind::I64};
    const Type u64{TypeKind::U64};

    CHECK(integer_fits(127, false, i8));
    CHECK_FALSE(integer_fits(128, false, i8));
    CHECK(integer_fits(128, true, i8));
    CHECK_FALSE(integer_fits(129, true, i8));
    CHECK(integer_fits(0, true, i8));

    CHECK(integer_fits(255, false, u8));
    CHECK_FALSE(integer_fits(256, false, u8));
    CHECK(integer_fits(0, true, u8));
    CHECK_FALSE(integer_fits(1, true, u8));

    CHECK(integer_fits(9'223'372'036'854'775'808ULL, true, i64));
    CHECK_FALSE(integer_fits(9'223'372'036'854'775'808ULL, false, i64));
    CHECK(integer_fits(std::numeric_limits<std::uint64_t>::max(), false, u64));
    CHECK_FALSE(integer_fits(std::numeric_limits<std::uint64_t>::max(), true, i64));

    CHECK_FALSE(integer_fits(0, false, Type{TypeKind::Bool}));
}
