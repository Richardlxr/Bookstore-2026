#include "bookstore/types.h"

#include <gtest/gtest.h>

namespace bookstore {

TEST(FixedStrTest, DefaultInitialization) {
    FixedStr<31> str;

    EXPECT_STREQ(str.c_str(), "");
    EXPECT_EQ(str.size(), 0);
    EXPECT_EQ(str.capacity(), 30);
}

TEST(FixedStrTest, Construction) {
    FixedStr<5> str("abcd");

    EXPECT_STREQ(str.c_str(), "abcd");
    EXPECT_EQ(str.size(), 4);

    EXPECT_THROW(FixedStr<5>("abcde"), std::length_error);

    EXPECT_THROW(FixedStr<5>(std::string_view("a\0b", 3)), std::invalid_argument);
}

TEST(FixedStrTest, CopyAndAssignment) {
    FixedStr<31> a("hello");
    FixedStr<31> b(a);
    FixedStr<31> c;

    c = a;

    EXPECT_EQ(a, b);
    EXPECT_EQ(a, c);

    c = FixedStr<31>("hi");

    EXPECT_NE(a, c);
    EXPECT_STREQ(c.c_str(), "hi");
}

TEST(FixedStrTest, Comparison) {
    FixedStr<31> a("abc");
    FixedStr<31> b("abd");
    FixedStr<31> c("abc");
    FixedStr<31> d("abcd");

    EXPECT_EQ(a, c);
    EXPECT_NE(a, b);

    EXPECT_LT(a, b);
    EXPECT_GT(b, a);

    EXPECT_LE(a, c);
    EXPECT_GE(a, c);

    EXPECT_LT(a, d);
}

TEST(TypesTest, DefaultInitialization) {
    AccountRecord account;
    BookInfo book;
    FinanceLog finance_log;
    Log log;
    FinanceReport finance_report;
    EmployeeActivity employee_activity;
    EmployeeReport employee_report;
    SystemLog system_log;

    EXPECT_EQ(account.user_id, UserId{});
    EXPECT_EQ(account.password, Password{});
    EXPECT_EQ(account.privilege, Privilege::GUEST);

    EXPECT_EQ(book.isbn, Isbn{});
    EXPECT_EQ(book.name, BookName{});
    EXPECT_EQ(book.author, Author{});
    EXPECT_EQ(book.keywords, Keywords{});
    EXPECT_EQ(book.stock, 0);
    EXPECT_EQ(book.price, 0);

    EXPECT_EQ(finance_log.id, 0U);
    EXPECT_EQ(finance_log.money, 0);
    EXPECT_FALSE(finance_log.is_income);
    EXPECT_EQ(finance_log.operator_id, UserId{});
    EXPECT_EQ(finance_log.isbn, Isbn{});
    EXPECT_EQ(finance_log.quantity, 0U);

    EXPECT_EQ(log.log_id, 0U);
    EXPECT_EQ(log.operator_id, UserId{});
    EXPECT_EQ(log.operator_privilege, Privilege::GUEST);
    EXPECT_EQ(log.behavior_type, BehaviorType::SU);
    EXPECT_FALSE(log.user_id.has_value());
    EXPECT_FALSE(log.isbn.has_value());

    EXPECT_EQ(finance_report.total_income, 0);
    EXPECT_EQ(finance_report.total_cost, 0);
    EXPECT_EQ(finance_report.net_profit, 0);
    EXPECT_EQ(finance_report.total_record_count, 0U);
    EXPECT_TRUE(finance_report.finance_logs.empty());

    EXPECT_EQ(employee_activity.operator_id, UserId{});
    EXPECT_EQ(employee_activity.operation_count, 0U);
    EXPECT_TRUE(employee_activity.operations.empty());

    EXPECT_EQ(employee_report.total_operation_count, 0U);
    EXPECT_TRUE(employee_report.employees.empty());

    EXPECT_TRUE(system_log.operation_logs.empty());
    EXPECT_TRUE(system_log.finance_logs.empty());
}

TEST(TypesTest, AccountRecordComparison) {
    AccountRecord a{UserId("root"), UserName("test"), Password("password"), Privilege::ADMIN};

    AccountRecord b = a;

    EXPECT_EQ(a, b);

    b.privilege = Privilege::CUSTOMER;

    EXPECT_NE(a, b);
    EXPECT_GT(a, b);
}

TEST(TypesTest, BookInfoComparison) {
    BookInfo a{Isbn("001"), BookName("C++"), Author("author"), Keywords("programming"), 10, 1000};

    BookInfo b;

    b = a;

    EXPECT_EQ(a, b);

    b.price = 2000;

    EXPECT_NE(a, b);
    EXPECT_LT(a, b);

    b = a;
    b.stock = 20;

    EXPECT_NE(a, b);
    EXPECT_LT(a, b);
}

TEST(TypesTest, FinanceLogComparison) {
    FinanceLog a{1, 1000, true, UserId("user1"), Isbn("001"), 10};

    FinanceLog b = a;

    EXPECT_EQ(a, b);

    b.operator_id = UserId("user2");

    EXPECT_NE(a, b);
    EXPECT_LT(a, b);
}

TEST(TypesTest, FormatMoneyHandlesZeroPositiveAndNegative) {
    EXPECT_EQ(format_money(0), "0.00");
    EXPECT_EQ(format_money(5), "0.05");
    EXPECT_EQ(format_money(50), "0.50");
    EXPECT_EQ(format_money(1234), "12.34");
    EXPECT_EQ(format_money(-5), "-0.05");
    EXPECT_EQ(format_money(-50), "-0.50");
    EXPECT_EQ(format_money(-1234), "-12.34");
}

TEST(TypesTest, LogComparison) {
    Log a{1, UserId("root"), Privilege::ADMIN, BehaviorType::SELECT, std::nullopt, std::nullopt};

    Log b = a;

    EXPECT_EQ(a, b);

    b.isbn = Isbn("001");

    EXPECT_NE(a, b);
    EXPECT_LT(a, b);

    a = b;

    EXPECT_EQ(a, b);
}

} // namespace bookstore