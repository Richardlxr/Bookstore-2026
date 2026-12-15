
#include "bookstore/validator.h"
#include "error/error.h"
#include <cstdint>
#include <gtest/gtest.h>
#include <limits>
#include <string>
#include <string_view>

using namespace bookstore::validator;
using bookstore::BookStoreError;

// ==================== Line ====================

TEST(ValidatorTest, Line) {
    EXPECT_TRUE(is_valid_line(""));
    EXPECT_TRUE(is_valid_line("show"));
    EXPECT_TRUE(is_valid_line("  show  "));
    EXPECT_TRUE(is_valid_line(" !~"));

    EXPECT_FALSE(is_valid_line("show\t"));
    EXPECT_FALSE(is_valid_line("show\r"));
    EXPECT_FALSE(is_valid_line("show\n"));
    EXPECT_FALSE(is_valid_line("\x7F"));
    EXPECT_FALSE(is_valid_line("中文"));
    EXPECT_FALSE(is_valid_line(std::string_view("a\0b", 3)));
}

// ==================== Account ====================

TEST(ValidatorTest, UserID) {
    EXPECT_TRUE(is_valid_user_id("root"));
    EXPECT_TRUE(is_valid_user_id("User_123"));
    EXPECT_TRUE(is_valid_user_id("_"));
    EXPECT_TRUE(is_valid_user_id(std::string(30, 'a')));

    EXPECT_FALSE(is_valid_user_id(""));
    EXPECT_FALSE(is_valid_user_id(std::string(31, 'a')));
    EXPECT_FALSE(is_valid_user_id("user-name"));
    EXPECT_FALSE(is_valid_user_id("user name"));
    EXPECT_FALSE(is_valid_user_id("user@name"));
    EXPECT_FALSE(is_valid_user_id(std::string_view("a\0b", 3)));
}

TEST(ValidatorTest, Password) {
    EXPECT_TRUE(is_valid_password("Password_123"));
    EXPECT_TRUE(is_valid_password("0"));
    EXPECT_TRUE(is_valid_password(std::string(30, 'a')));

    EXPECT_FALSE(is_valid_password(""));
    EXPECT_FALSE(is_valid_password(std::string(31, 'a')));
    EXPECT_FALSE(is_valid_password("abc!"));
    EXPECT_FALSE(is_valid_password("abc def"));
}

TEST(ValidatorTest, Username) {
    EXPECT_TRUE(is_valid_username("Richard"));
    EXPECT_TRUE(is_valid_username("User!@#$"));
    EXPECT_TRUE(is_valid_username(std::string(30, 'a')));

    EXPECT_FALSE(is_valid_username(""));
    EXPECT_FALSE(is_valid_username(std::string(31, 'a')));
    EXPECT_FALSE(is_valid_username("User Name"));
    EXPECT_FALSE(is_valid_username("User\tName"));
    EXPECT_FALSE(is_valid_username("中文"));
}

TEST(ValidatorTest, Privilege) {
    EXPECT_TRUE(is_valid_privilege("1"));
    EXPECT_TRUE(is_valid_privilege("3"));
    EXPECT_TRUE(is_valid_privilege("7"));

    EXPECT_FALSE(is_valid_privilege(""));
    EXPECT_FALSE(is_valid_privilege("0"));
    EXPECT_FALSE(is_valid_privilege("2"));
    EXPECT_FALSE(is_valid_privilege("8"));
    EXPECT_FALSE(is_valid_privilege("01"));
    EXPECT_FALSE(is_valid_privilege("13"));
    EXPECT_FALSE(is_valid_privilege("a"));
}

// ==================== Book ====================

TEST(ValidatorTest, ISBN) {
    EXPECT_TRUE(is_valid_isbn("123456789"));
    EXPECT_TRUE(is_valid_isbn("ISBN-123"));
    EXPECT_TRUE(is_valid_isbn(std::string(20, '1')));

    EXPECT_FALSE(is_valid_isbn(""));
    EXPECT_FALSE(is_valid_isbn(std::string(21, '1')));
    EXPECT_FALSE(is_valid_isbn("ISBN 123"));
    EXPECT_FALSE(is_valid_isbn("ISBN\t123"));
}

TEST(ValidatorTest, BookName) {
    EXPECT_TRUE(is_valid_book_name("C++Primer"));
    EXPECT_TRUE(is_valid_book_name("C++-Primer"));
    EXPECT_TRUE(is_valid_book_name(std::string(60, 'a')));

    EXPECT_FALSE(is_valid_book_name(""));
    EXPECT_FALSE(is_valid_book_name(std::string(61, 'a')));
    EXPECT_FALSE(is_valid_book_name("C++ Primer"));
    EXPECT_FALSE(is_valid_book_name("C++\"Primer"));
    EXPECT_FALSE(is_valid_book_name(std::string_view("a\0b", 3)));
}

TEST(ValidatorTest, Author) {
    EXPECT_TRUE(is_valid_author("Author"));
    EXPECT_TRUE(is_valid_author("Author_123"));
    EXPECT_TRUE(is_valid_author(std::string(60, 'a')));

    EXPECT_FALSE(is_valid_author(""));
    EXPECT_FALSE(is_valid_author(std::string(61, 'a')));
    EXPECT_FALSE(is_valid_author("Author Name"));
    EXPECT_FALSE(is_valid_author("Author\"Name"));
}

TEST(ValidatorTest, Keyword) {
    EXPECT_TRUE(is_valid_keyword("C++"));
    EXPECT_TRUE(is_valid_keyword("Math"));
    EXPECT_TRUE(is_valid_keyword(std::string(60, 'a')));

    EXPECT_FALSE(is_valid_keyword(""));
    EXPECT_FALSE(is_valid_keyword(std::string(61, 'a')));
    EXPECT_FALSE(is_valid_keyword("C++|Math"));
    EXPECT_FALSE(is_valid_keyword("C++ Math"));
    EXPECT_FALSE(is_valid_keyword("C++\"Math"));
}

TEST(ValidatorTest, Keywords) {
    EXPECT_TRUE(is_valid_keywords("C++"));
    EXPECT_TRUE(is_valid_keywords("C++|Math|Physics"));
    EXPECT_TRUE(is_valid_keywords("abc|abcd"));
    EXPECT_TRUE(is_valid_keywords("abc|ABC"));
    EXPECT_TRUE(is_valid_keywords(std::string(60, 'a')));

    // Empty segments.
    EXPECT_FALSE(is_valid_keywords(""));
    EXPECT_FALSE(is_valid_keywords("|"));
    EXPECT_FALSE(is_valid_keywords("|abc"));
    EXPECT_FALSE(is_valid_keywords("abc|"));
    EXPECT_FALSE(is_valid_keywords("abc||def"));

    // Duplicate keywords.
    EXPECT_FALSE(is_valid_keywords("abc|abc"));
    EXPECT_FALSE(is_valid_keywords("abc|def|abc"));

    // Invalid characters and length.
    EXPECT_FALSE(is_valid_keywords("abc|d ef"));
    EXPECT_FALSE(is_valid_keywords("abc|d\"ef"));
    EXPECT_FALSE(is_valid_keywords(std::string(61, 'a')));
}

TEST(ValidatorTest, KeywordsCapacityBoundary) {
    std::string keywords;

    // 30 distinct single-character keywords.
    for (char c = 'A'; c <= '^'; ++c) {
        if (!keywords.empty()) {
            keywords += '|';
        }
        keywords += c;
    }

    ASSERT_EQ(keywords.size(), 59);
    EXPECT_TRUE(is_valid_keywords(keywords));

    // 60 characters: still legal.
    keywords += 'a';
    ASSERT_EQ(keywords.size(), 60);
    EXPECT_TRUE(is_valid_keywords(keywords));

    // 61 characters: exceeds maximum length.
    keywords += 'b';
    EXPECT_FALSE(is_valid_keywords(keywords));
}

// ==================== Integer ====================

TEST(ValidatorTest, Quantity) {
    EXPECT_EQ(parse_quantity("1"), 1);
    EXPECT_EQ(parse_quantity("123"), 123);
    EXPECT_EQ(parse_quantity("2147483647"), std::numeric_limits<std::int32_t>::max());

    EXPECT_THROW(parse_quantity("0"), BookStoreError);
    EXPECT_THROW(parse_quantity(""), BookStoreError);
    EXPECT_THROW(parse_quantity("-1"), BookStoreError);
    EXPECT_THROW(parse_quantity("+1"), BookStoreError);
    EXPECT_THROW(parse_quantity("01"), BookStoreError);
    EXPECT_THROW(parse_quantity("1.0"), BookStoreError);
    EXPECT_THROW(parse_quantity("123abc"), BookStoreError);
    EXPECT_THROW(parse_quantity(" 123"), BookStoreError);
    EXPECT_THROW(parse_quantity("123 "), BookStoreError);
    EXPECT_THROW(parse_quantity("2147483648"), BookStoreError);
    EXPECT_THROW(parse_quantity("10000000000"), BookStoreError);
}

TEST(ValidatorTest, Count) {
    EXPECT_EQ(parse_count("0"), 0);
    EXPECT_EQ(parse_count("1"), 1);
    EXPECT_EQ(parse_count("123"), 123);
    EXPECT_EQ(parse_count("2147483647"), std::numeric_limits<std::int32_t>::max());

    EXPECT_THROW(parse_count(""), BookStoreError);
    EXPECT_THROW(parse_count("00"), BookStoreError);
    EXPECT_THROW(parse_count("-1"), BookStoreError);
    EXPECT_THROW(parse_count("1.0"), BookStoreError);
    EXPECT_THROW(parse_count("2147483648"), BookStoreError);
    EXPECT_THROW(parse_count(std::string_view("12\0", 3)), BookStoreError);
}

// ==================== Finance ====================

TEST(ValidatorTest, Price) {
    EXPECT_EQ(parse_price("0"), 0);
    EXPECT_EQ(parse_price("0.0"), 0);
    EXPECT_EQ(parse_price("0.00"), 0);

    EXPECT_EQ(parse_price("0.01"), 1);
    EXPECT_EQ(parse_price("0.1"), 10);
    EXPECT_EQ(parse_price("0.10"), 10);
    EXPECT_EQ(parse_price("0.99"), 99);

    EXPECT_EQ(parse_price("1"), 100);
    EXPECT_EQ(parse_price("1.0"), 100);
    EXPECT_EQ(parse_price("1.00"), 100);
    EXPECT_EQ(parse_price("1.2"), 120);
    EXPECT_EQ(parse_price("1.23"), 123);

    EXPECT_EQ(parse_price("123"), 12300);
    EXPECT_EQ(parse_price("123.4"), 12340);
    EXPECT_EQ(parse_price("123.45"), 12345);
}

TEST(ValidatorTest, InvalidPrice) {
    EXPECT_THROW(parse_price(""), BookStoreError);

    // Invalid signs.
    EXPECT_THROW(parse_price("-1"), BookStoreError);
    EXPECT_THROW(parse_price("+1"), BookStoreError);
    EXPECT_THROW(parse_price("-0.00"), BookStoreError);

    // Redundant leading zeros.
    EXPECT_THROW(parse_price("00"), BookStoreError);
    EXPECT_THROW(parse_price("01"), BookStoreError);
    EXPECT_THROW(parse_price("00.01"), BookStoreError);

    // Invalid decimal points.
    EXPECT_THROW(parse_price("."), BookStoreError);
    EXPECT_THROW(parse_price(".5"), BookStoreError);
    EXPECT_THROW(parse_price("1."), BookStoreError);
    EXPECT_THROW(parse_price("1.234"), BookStoreError);
    EXPECT_THROW(parse_price("1.2.3"), BookStoreError);

    // Invalid characters.
    EXPECT_THROW(parse_price("1e2"), BookStoreError);
    EXPECT_THROW(parse_price("1a"), BookStoreError);
    EXPECT_THROW(parse_price("1.a"), BookStoreError);
    EXPECT_THROW(parse_price(" 1"), BookStoreError);
    EXPECT_THROW(parse_price("1 "), BookStoreError);
    EXPECT_THROW(parse_price(std::string_view("1\0", 2)), BookStoreError);
}

TEST(ValidatorTest, PriceLengthBoundary) {
    // Exactly 13 characters.
    EXPECT_EQ(parse_price("9999999999999"), 999999999999900LL);

    EXPECT_EQ(parse_price("9999999999.99"), 999999999999LL);

    // 14 characters.
    EXPECT_THROW(parse_price("10000000000000"), BookStoreError);

    EXPECT_THROW(parse_price("10000000000.00"), BookStoreError);
}

TEST(ValidatorTest, TotalCost) {
    EXPECT_EQ(parse_total_cost("0.01"), 1);
    EXPECT_EQ(parse_total_cost("0.1"), 10);
    EXPECT_EQ(parse_total_cost("1"), 100);
    EXPECT_EQ(parse_total_cost("123.45"), 12345);

    // Total cost must be strictly positive.
    EXPECT_THROW(parse_total_cost("0"), BookStoreError);
    EXPECT_THROW(parse_total_cost("0.0"), BookStoreError);
    EXPECT_THROW(parse_total_cost("0.00"), BookStoreError);

    EXPECT_THROW(parse_total_cost("-1"), BookStoreError);
    EXPECT_THROW(parse_total_cost(""), BookStoreError);
    EXPECT_THROW(parse_total_cost("1.234"), BookStoreError);
}
