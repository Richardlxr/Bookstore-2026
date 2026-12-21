#include "validator/expect.h"

#include <gtest/gtest.h>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

using validation::expect;
using validation::ValidationError;

template <class T>
concept HasToBeConsistedOf = requires(T x) { expect(x).toBeConsistedOf(x); };

template <class T>
concept HasToMatch = requires(T x) { expect(x).toMatch(x); };

static_assert(!HasToBeConsistedOf<int>);
static_assert(!HasToMatch<int>);
static_assert(!HasToBeConsistedOf<std::string_view>);
static_assert(!HasToMatch<std::string_view>);
static_assert(HasToBeConsistedOf<std::string>);
static_assert(HasToMatch<std::string>);
static_assert(HasToBeConsistedOf<std::wstring>);
static_assert(HasToMatch<std::wstring>);
static_assert(HasToBeConsistedOf<std::u16string>);
static_assert(HasToBeConsistedOf<std::u32string>);

struct EqOnly {
    int value;

    bool operator==(const EqOnly& other) const { return value == other.value; }
};

struct LeOnly {
    int value;

    bool operator<=(const LeOnly& other) const { return value <= other.value; }
};

struct GeOnly {
    int value;

    bool operator>=(const GeOnly& other) const { return value >= other.value; }
};

struct PolymorphicBase {
    virtual ~PolymorphicBase() = default;
};

struct PolymorphicDerived : PolymorphicBase {};

struct PolymorphicGrandDerived : PolymorphicDerived {};

struct PolymorphicOther : PolymorphicBase {};

// ==================== Basic Comparison & Equality ====================

TEST(ExpectTest, ToBeEquality) {
    const int x = 42;
    EXPECT_NO_THROW(expect(x).toBe(42));
    EXPECT_ANY_THROW(expect(x).toBe(7));

    const EqOnly a{10};
    const EqOnly b{10};
    const EqOnly c{20};
    EXPECT_NO_THROW(expect(a).toBe(b));
    EXPECT_ANY_THROW(expect(a).toBe(c));
}

TEST(ExpectTest, LeAndGeBounds) {
    const int x = 10;
    EXPECT_NO_THROW(expect(x).le(10));
    EXPECT_NO_THROW(expect(x).le(20));
    EXPECT_ANY_THROW(expect(x).le(9));

    EXPECT_NO_THROW(expect(x).ge(10));
    EXPECT_NO_THROW(expect(x).ge(5));
    EXPECT_ANY_THROW(expect(x).ge(11));

    const LeOnly le_val{5};
    EXPECT_NO_THROW(expect(le_val).le(LeOnly{5}));
    EXPECT_NO_THROW(expect(le_val).le(LeOnly{6}));
    EXPECT_ANY_THROW(expect(le_val).le(LeOnly{4}));

    const GeOnly ge_val{5};
    EXPECT_NO_THROW(expect(ge_val).ge(GeOnly{5}));
    EXPECT_NO_THROW(expect(ge_val).ge(GeOnly{4}));
    EXPECT_ANY_THROW(expect(ge_val).ge(GeOnly{6}));
}

TEST(ExpectTest, ToBeOneOf) {
    const int x = 3;
    EXPECT_NO_THROW(expect(x).toBeOneOf(3));
    EXPECT_ANY_THROW(expect(x).toBeOneOf(1));

    EXPECT_NO_THROW(expect(x).toBeOneOf(3, 5, 7));
    EXPECT_NO_THROW(expect(x).toBeOneOf(1, 3, 7));
    EXPECT_NO_THROW(expect(x).toBeOneOf(1, 2, 3));
    EXPECT_ANY_THROW(expect(x).toBeOneOf(1, 2, 4, 5));

    const EqOnly target{7};
    EXPECT_NO_THROW(expect(target).toBeOneOf(EqOnly{1}, EqOnly{3}, EqOnly{7}));
    EXPECT_ANY_THROW(expect(target).toBeOneOf(EqOnly{1}, EqOnly{3}, EqOnly{5}));
}

// ==================== Polymorphic Type Check ====================

TEST(ExpectTest, ToBeDerivedTypeCheck) {
    PolymorphicDerived derived;
    PolymorphicBase& derived_ref = derived;
    EXPECT_NO_THROW(expect(derived_ref).toBe<PolymorphicDerived>());
    EXPECT_ANY_THROW(expect(derived_ref).toBe<PolymorphicOther>());

    PolymorphicBase base;
    PolymorphicBase& base_ref = base;
    EXPECT_ANY_THROW(expect(base_ref).toBe<PolymorphicDerived>());
    EXPECT_NO_THROW(expect(base_ref).toBe<PolymorphicBase>());

    PolymorphicOther other;
    PolymorphicBase& other_ref = other;
    EXPECT_NO_THROW(expect(other_ref).toBe<PolymorphicOther>());
    EXPECT_ANY_THROW(expect(other_ref).toBe<PolymorphicDerived>());

    // Multi-level inheritance and const base reference.
    PolymorphicGrandDerived grand;
    const PolymorphicBase& grand_ref = grand;
    EXPECT_NO_THROW(expect(grand_ref).toBe<PolymorphicGrandDerived>());
    EXPECT_NO_THROW(expect(grand_ref).toBe<PolymorphicDerived>());
    EXPECT_NO_THROW(expect(grand_ref).toBe<PolymorphicBase>());
    EXPECT_ANY_THROW(expect(grand_ref).toBe<PolymorphicOther>());

    // Negation applies to toBe<U>() as well.
    EXPECT_NO_THROW(expect(base_ref).Not().toBe<PolymorphicDerived>());
    EXPECT_NO_THROW(expect(other_ref).Not().toBe<PolymorphicDerived>());
    EXPECT_ANY_THROW(expect(derived_ref).Not().toBe<PolymorphicDerived>());
    EXPECT_ANY_THROW(expect(grand_ref).Not().toBe<PolymorphicDerived>());
}

// ==================== Chaining & Not() Semantics ====================

TEST(ExpectTest, QuantitySpecExample) {
    EXPECT_NO_THROW(expect(1).ge(1).And.le(10).And.Not().toBe(4));
    EXPECT_NO_THROW(expect(5).ge(1).And.le(10).And.Not().toBe(4));
    EXPECT_NO_THROW(expect(10).ge(1).And.le(10).And.Not().toBe(4));

    EXPECT_ANY_THROW(expect(0).ge(1).And.le(10).And.Not().toBe(4));
    EXPECT_ANY_THROW(expect(4).ge(1).And.le(10).And.Not().toBe(4));
    EXPECT_ANY_THROW(expect(11).ge(1).And.le(10).And.Not().toBe(4));
}

TEST(ExpectTest, NotAppliesToAllFollowingConditions) {
    // Spec: expect(x).Not().toBe(1).Or.toBe(2) means x != 1 && x != 2.
    EXPECT_ANY_THROW(expect(1).Not().toBe(1).Or.toBe(2));
    EXPECT_ANY_THROW(expect(2).Not().toBe(1).Or.toBe(2));
    EXPECT_NO_THROW(expect(3).Not().toBe(1).Or.toBe(2));

    // Spec: x in [10, 100] and not in {2, 3, 5, 7, 11}.
    auto check_spec = [](int x) {
        expect(x).ge(10).And.le(100).but.Not().toBeOneOf(2, 3, 5, 7).Or.toBe(11);
    };

    EXPECT_NO_THROW(check_spec(10));
    EXPECT_NO_THROW(check_spec(12));
    EXPECT_NO_THROW(check_spec(100));

    EXPECT_ANY_THROW(check_spec(9));
    EXPECT_ANY_THROW(check_spec(11));
    EXPECT_ANY_THROW(check_spec(101));
}

TEST(ExpectTest, NotWithLeGeAndToBeOneOf) {
    EXPECT_NO_THROW(expect(5).Not().le(3));
    EXPECT_ANY_THROW(expect(3).Not().le(3));
    EXPECT_ANY_THROW(expect(2).Not().le(3));

    EXPECT_NO_THROW(expect(5).Not().ge(10));
    EXPECT_ANY_THROW(expect(10).Not().ge(10));
    EXPECT_ANY_THROW(expect(12).Not().ge(10));

    EXPECT_NO_THROW(expect(4).Not().toBeOneOf(1, 2, 3));
    EXPECT_ANY_THROW(expect(2).Not().toBeOneOf(1, 2, 3));
}

// ==================== std::basic_string<CharT> ====================

TEST(ExpectTest, StringToBeConsistedOf) {
    // Exact example from docs/bonus.md (right-hand side is a string literal).
    EXPECT_NO_THROW(expect(std::string("1024.00")).toBeConsistedOf("42.01"));
    EXPECT_NO_THROW(expect(std::string("1024.00")).toBeConsistedOf(std::string("42.01")));
    EXPECT_ANY_THROW(expect(std::string("1024.99")).toBeConsistedOf("42.01"));

    // Empty string boundaries.
    EXPECT_NO_THROW(expect(std::string("")).toBeConsistedOf("abc"));
    EXPECT_NO_THROW(expect(std::string("")).toBeConsistedOf(""));
    EXPECT_ANY_THROW(expect(std::string("a")).toBeConsistedOf(""));

    // Negation with toBeConsistedOf (including vacuous empty-string boundary).
    EXPECT_NO_THROW(expect(std::string("abc")).Not().toBeConsistedOf("ab"));
    EXPECT_ANY_THROW(expect(std::string("ab")).Not().toBeConsistedOf("ab"));
    EXPECT_ANY_THROW(expect(std::string("")).Not().toBeConsistedOf("abc"));
    EXPECT_ANY_THROW(expect(std::string("")).Not().toBeConsistedOf(""));
    EXPECT_NO_THROW(expect(std::string("a")).Not().toBeConsistedOf(""));
}

TEST(ExpectTest, BasicStringOtherCharTypesToBeConsistedOf) {
    const std::wstring wnum = L"1024.00";
    EXPECT_NO_THROW(expect(wnum).toBeConsistedOf(std::wstring(L"42.01")));
    EXPECT_NO_THROW(expect(wnum).toBeConsistedOf(L"42.01"));
    EXPECT_ANY_THROW(expect(std::wstring(L"1024.99")).toBeConsistedOf(std::wstring(L"42.01")));

    const std::u16string u16s = u"1024";
    EXPECT_NO_THROW(expect(u16s).toBeConsistedOf(std::u16string(u"4210")));
    EXPECT_ANY_THROW(expect(std::u16string(u"1029")).toBeConsistedOf(std::u16string(u"4210")));

    const std::u32string u32s = U"abca";
    EXPECT_NO_THROW(expect(u32s).toBeConsistedOf(std::u32string(U"abc")));
    EXPECT_ANY_THROW(expect(std::u32string(U"abcd")).toBeConsistedOf(std::u32string(U"abc")));
}

TEST(ExpectTest, StringToMatch) {
    EXPECT_NO_THROW(expect(std::string("1024.00")).toMatch(std::string(R"([0-9]+\.[0-9]{2})")));
    EXPECT_NO_THROW(expect(std::string("1024.00")).toMatch(R"([0-9]+\.[0-9]{2})"));
    EXPECT_ANY_THROW(expect(std::string("1024.0")).toMatch(std::string(R"([0-9]+\.[0-9]{2})")));
    EXPECT_ANY_THROW(expect(std::string("abc1024.00def")).toMatch(R"([0-9]+\.[0-9]{2})"));

    // std::wstring regex match.
    EXPECT_NO_THROW(expect(std::wstring(L"2026")).toMatch(std::wstring(L"[0-9]{4}")));
    EXPECT_ANY_THROW(expect(std::wstring(L"202a")).toMatch(std::wstring(L"[0-9]{4}")));

    // Negation with toMatch.
    EXPECT_NO_THROW(expect(std::string("abc")).Not().toMatch("[0-9]+"));
    EXPECT_ANY_THROW(expect(std::string("123")).Not().toMatch("[0-9]+"));
}

TEST(ExpectTest, ChainedStringAndGeneralConditions) {
    const std::string price = "12.50";
    EXPECT_NO_THROW(expect(price)
                        .toBeConsistedOf("0123456789.")
                        .And.toMatch(R"([0-9]+\.[0-9]{2})")
                        .but.Not()
                        .toBe(std::string("0.00"))
                        .Or.toBe(std::string("99.99")));

    const std::string forbidden = "99.99";
    EXPECT_ANY_THROW(expect(forbidden)
                         .toBeConsistedOf("0123456789.")
                         .And.toMatch(R"([0-9]+\.[0-9]{2})")
                         .but.Not()
                         .toBe(std::string("0.00"))
                         .Or.toBe(std::string("99.99")));

    // Not() applies across chained string predicates as well.
    EXPECT_NO_THROW(expect(std::string("abc")).Not().toBeConsistedOf("ab").Or.toMatch("[0-9]+"));
    EXPECT_ANY_THROW(expect(std::string("123")).Not().toBeConsistedOf("ab").Or.toMatch("[0-9]+"));
    EXPECT_ANY_THROW(expect(std::string("ab")).Not().toBeConsistedOf("ab").Or.toMatch("[0-9]+"));
}

TEST(ExpectTest, ThrowsPublicValidationError) {
    EXPECT_THROW(expect(1).toBe(2), ValidationError);
    EXPECT_THROW(expect(1).toBe(2), std::runtime_error);
    EXPECT_THROW(expect(1).toBe(2), std::exception);
}

} // namespace
