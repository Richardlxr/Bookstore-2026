#include "bookstore/log_manager.h"
#include "bookstore/session_context.h"
#include "bookstore/types.h"
#include "error/error.h"

#include <cstddef>
#include <filesystem>
#include <gtest/gtest.h>
#include <memory>
#include <optional>
#include <string>

namespace fs = std::filesystem;

namespace bookstore {

class LogManagerTest : public ::testing::Test {
protected:
    fs::path test_dir_;
    std::string log_db_path_;

    std::unique_ptr<SessionContext> session_context_;
    std::unique_ptr<LogManager> log_manager_;

    void reset_runtime() {
        log_manager_.reset();
        session_context_.reset();

        session_context_ = std::make_unique<SessionContext>();
        log_manager_ = std::make_unique<LogManager>(log_db_path_, *session_context_);
    }

    void login_admin() { session_context_->log_in(UserId("root"), Privilege::ADMIN); }
    void login_employee(const char* id = "emp1") {
        session_context_->log_in(UserId(id), Privilege::EMPLOYEE);
    }
    void login_customer(const char* id = "cust1") {
        session_context_->log_in(UserId(id), Privilege::CUSTOMER);
    }

    void SetUp() override {
        const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
        const std::string test_name = info != nullptr ? info->name() : "default";

        test_dir_ = fs::temp_directory_path() / "bookstore_log_manager_test" / test_name;
        fs::remove_all(test_dir_);
        fs::create_directories(test_dir_);

        log_db_path_ = (test_dir_ / "log").string();
        reset_runtime();
    }

    void TearDown() override {
        log_manager_.reset();
        session_context_.reset();
        fs::remove_all(test_dir_);
    }
};

TEST_F(LogManagerTest, PrivilegeEnforcementForAdminQueries) {
    // Guest {0}
    EXPECT_THROW(log_manager_->show_finance(std::nullopt), BookStoreError);
    EXPECT_THROW(log_manager_->report_finance(), BookStoreError);
    EXPECT_THROW(log_manager_->report_employee(), BookStoreError);
    EXPECT_THROW(log_manager_->show_log(), BookStoreError);

    // Customer {1}
    login_customer();
    EXPECT_THROW(log_manager_->show_finance(std::nullopt), BookStoreError);
    EXPECT_THROW(log_manager_->report_finance(), BookStoreError);
    EXPECT_THROW(log_manager_->report_employee(), BookStoreError);
    EXPECT_THROW(log_manager_->show_log(), BookStoreError);

    // Employee {3}
    login_employee();
    EXPECT_THROW(log_manager_->show_finance(std::nullopt), BookStoreError);
    EXPECT_THROW(log_manager_->report_finance(), BookStoreError);
    EXPECT_THROW(log_manager_->report_employee(), BookStoreError);
    EXPECT_THROW(log_manager_->show_log(), BookStoreError);

    // Admin {7}
    login_admin();
    EXPECT_NO_THROW(log_manager_->show_finance(std::nullopt));
    EXPECT_NO_THROW(log_manager_->report_finance());
    EXPECT_NO_THROW(log_manager_->report_employee());
    EXPECT_NO_THROW(log_manager_->show_log());
}

TEST_F(LogManagerTest, EmptyDatabasesReturnCleanZeroReports) {
    login_admin();

    const auto all_finance = log_manager_->show_finance(std::nullopt);
    EXPECT_EQ(all_finance.first, 0);
    EXPECT_EQ(all_finance.second, 0);

    const auto zero_count = log_manager_->show_finance(0);
    EXPECT_EQ(zero_count.first, -1);
    EXPECT_EQ(zero_count.second, -1);

    EXPECT_THROW(log_manager_->show_finance(1), BookStoreError);

    const FinanceReport finance_report = log_manager_->report_finance();
    EXPECT_EQ(finance_report.total_income, 0);
    EXPECT_EQ(finance_report.total_cost, 0);
    EXPECT_EQ(finance_report.net_profit, 0);
    EXPECT_EQ(finance_report.total_record_count, 0U);
    EXPECT_TRUE(finance_report.finance_logs.empty());

    const EmployeeReport employee_report = log_manager_->report_employee();
    EXPECT_EQ(employee_report.total_operation_count, 0U);
    EXPECT_TRUE(employee_report.employees.empty());

    const SystemLog system_log = log_manager_->show_log();
    EXPECT_TRUE(system_log.operation_logs.empty());
    EXPECT_TRUE(system_log.finance_logs.empty());
}

TEST_F(LogManagerTest, ShowFinanceAggregatesAllAndTailCounts) {
    log_manager_->record_finance(false, 50000, UserId("emp1"), Isbn("ISBN-1"), 10);
    log_manager_->record_finance(true, 12050, UserId("cust1"), Isbn("ISBN-1"), 2);
    log_manager_->record_finance(false, 10000, UserId("emp2"), Isbn("ISBN-2"), 5);
    log_manager_->record_finance(true, 25000, UserId("cust2"), Isbn("ISBN-2"), 4);

    login_admin();

    EXPECT_EQ(log_manager_->show_finance(std::nullopt), (std::pair<Money, Money>{37050, 60000}));
    EXPECT_EQ(log_manager_->show_finance(0), (std::pair<Money, Money>{-1, -1}));
    EXPECT_EQ(log_manager_->show_finance(1), (std::pair<Money, Money>{25000, 0}));
    EXPECT_EQ(log_manager_->show_finance(2), (std::pair<Money, Money>{25000, 10000}));
    EXPECT_EQ(log_manager_->show_finance(3), (std::pair<Money, Money>{37050, 10000}));
    EXPECT_EQ(log_manager_->show_finance(4), (std::pair<Money, Money>{37050, 60000}));
    EXPECT_THROW(log_manager_->show_finance(5), BookStoreError);
}

TEST_F(LogManagerTest, ReportFinanceComputesTotalsNetProfitAndMatchesFullTable) {
    log_manager_->record_finance(false, 50000, UserId("emp1"), Isbn("978-1"), 10);
    log_manager_->record_finance(true, 18025, UserId("cust1"), Isbn("978-1"), 3);
    log_manager_->record_finance(true, 9500, UserId("cust2"), Isbn("978-1"), 1);

    login_admin();

    const FinanceReport report = log_manager_->report_finance();
    const SystemLog full_log = log_manager_->show_log();

    EXPECT_EQ(report.total_record_count, 3U);
    EXPECT_EQ(report.total_income, 27525);
    EXPECT_EQ(report.total_cost, 50000);
    EXPECT_EQ(report.net_profit, -22475);
    ASSERT_EQ(report.finance_logs.size(), 3U);

    EXPECT_EQ(report.finance_logs, full_log.finance_logs);

    EXPECT_EQ(report.finance_logs[0],
              (FinanceLog{1, 50000, false, UserId("emp1"), Isbn("978-1"), 10}));
    EXPECT_EQ(report.finance_logs[1],
              (FinanceLog{2, 18025, true, UserId("cust1"), Isbn("978-1"), 3}));
    EXPECT_EQ(report.finance_logs[2],
              (FinanceLog{3, 9500, true, UserId("cust2"), Isbn("978-1"), 1}));

    // Additional sale flips net profit positive.
    log_manager_->record_finance(true, 30000, UserId("cust3"), Isbn("978-1"), 4);

    const FinanceReport positive_report = log_manager_->report_finance();
    EXPECT_EQ(positive_report.total_record_count, 4U);
    EXPECT_EQ(positive_report.total_income, 57525);
    EXPECT_EQ(positive_report.total_cost, 50000);
    EXPECT_EQ(positive_report.net_profit, 7525);
}

TEST_F(LogManagerTest, ShowLogReturnsAllRolesAndFinanceOrderedById) {
    log_manager_->record_operation(
        UserId{}, Privilege::GUEST, BehaviorType::REGISTER, UserId("cust1"));
    log_manager_->record_operation(UserId{}, Privilege::GUEST, BehaviorType::SU, UserId("root"));
    log_manager_->record_operation(
        UserId("root"), Privilege::ADMIN, BehaviorType::USERADD, UserId("emp1"));
    log_manager_->record_operation(
        UserId("emp1"), Privilege::EMPLOYEE, BehaviorType::SELECT, std::nullopt, Isbn("B-01"));
    log_manager_->record_operation(
        UserId("cust1"), Privilege::CUSTOMER, BehaviorType::BUY, std::nullopt, Isbn("B-01"));

    log_manager_->record_finance(false, 2000, UserId("emp1"), Isbn("B-01"), 5);
    log_manager_->record_finance(true, 800, UserId("cust1"), Isbn("B-01"), 1);

    login_admin();

    const SystemLog system_log = log_manager_->show_log();
    ASSERT_EQ(system_log.operation_logs.size(), 5U);
    ASSERT_EQ(system_log.finance_logs.size(), 2U);

    EXPECT_EQ(
        system_log.operation_logs[0],
        (Log{
            1, UserId{}, Privilege::GUEST, BehaviorType::REGISTER, UserId("cust1"), std::nullopt}));
    EXPECT_EQ(system_log.operation_logs[1],
              (Log{2, UserId{}, Privilege::GUEST, BehaviorType::SU, UserId("root"), std::nullopt}));
    EXPECT_EQ(system_log.operation_logs[2],
              (Log{3,
                   UserId("root"),
                   Privilege::ADMIN,
                   BehaviorType::USERADD,
                   UserId("emp1"),
                   std::nullopt}));
    EXPECT_EQ(system_log.operation_logs[3],
              (Log{4,
                   UserId("emp1"),
                   Privilege::EMPLOYEE,
                   BehaviorType::SELECT,
                   std::nullopt,
                   Isbn("B-01")}));
    EXPECT_EQ(system_log.operation_logs[4],
              (Log{5,
                   UserId("cust1"),
                   Privilege::CUSTOMER,
                   BehaviorType::BUY,
                   std::nullopt,
                   Isbn("B-01")}));

    EXPECT_EQ(system_log.finance_logs[0].id, 1U);
    EXPECT_EQ(system_log.finance_logs[1].id, 2U);
}

TEST_F(LogManagerTest, ReportEmployeeFiltersOnlyEmployeeAndGroupsByOperatorId) {
    // Interleaved operations from {0}, {1}, {7}, and two {3} employees out of alphabetical order.
    log_manager_->record_operation(UserId{}, Privilege::GUEST, BehaviorType::SU, UserId("root"));
    log_manager_->record_operation(
        UserId("root"), Privilege::ADMIN, BehaviorType::SELECT, std::nullopt, Isbn("ADMIN-BOOK"));
    log_manager_->record_operation(
        UserId("emp_b"), Privilege::EMPLOYEE, BehaviorType::SELECT, std::nullopt, Isbn("ISBN-1"));
    log_manager_->record_operation(
        UserId("cust1"), Privilege::CUSTOMER, BehaviorType::BUY, std::nullopt, Isbn("ISBN-1"));
    log_manager_->record_operation(
        UserId("emp_a"), Privilege::EMPLOYEE, BehaviorType::USERADD, UserId("cust2"));
    log_manager_->record_operation(
        UserId("emp_b"), Privilege::EMPLOYEE, BehaviorType::MODIFY, std::nullopt, Isbn("ISBN-1"));
    log_manager_->record_operation(
        UserId("emp_b"), Privilege::EMPLOYEE, BehaviorType::IMPORT, std::nullopt, Isbn("ISBN-1"));
    log_manager_->record_operation(
        UserId("emp_a"), Privilege::EMPLOYEE, BehaviorType::SELECT, std::nullopt, Isbn("ISBN-2"));

    login_admin();

    const EmployeeReport report = log_manager_->report_employee();
    EXPECT_EQ(report.total_operation_count, 5U);
    ASSERT_EQ(report.employees.size(), 2U);

    // Deterministic ascending order by operator_id: emp_a, then emp_b.
    const auto& emp_a = report.employees[0];
    EXPECT_EQ(emp_a.operator_id, UserId("emp_a"));
    EXPECT_EQ(emp_a.operation_count, 2U);
    ASSERT_EQ(emp_a.operations.size(), 2U);
    EXPECT_EQ(emp_a.operations[0].log_id, 5U);
    EXPECT_EQ(emp_a.operations[0].behavior_type, BehaviorType::USERADD);
    EXPECT_EQ(emp_a.operations[1].log_id, 8U);
    EXPECT_EQ(emp_a.operations[1].behavior_type, BehaviorType::SELECT);

    const auto& emp_b = report.employees[1];
    EXPECT_EQ(emp_b.operator_id, UserId("emp_b"));
    EXPECT_EQ(emp_b.operation_count, 3U);
    ASSERT_EQ(emp_b.operations.size(), 3U);
    EXPECT_EQ(emp_b.operations[0].log_id, 3U);
    EXPECT_EQ(emp_b.operations[0].behavior_type, BehaviorType::SELECT);
    EXPECT_EQ(emp_b.operations[1].log_id, 6U);
    EXPECT_EQ(emp_b.operations[1].behavior_type, BehaviorType::MODIFY);
    EXPECT_EQ(emp_b.operations[2].log_id, 7U);
    EXPECT_EQ(emp_b.operations[2].behavior_type, BehaviorType::IMPORT);
}

TEST_F(LogManagerTest, CrossRestartPersistenceAndScopedDatabaseFiles) {
    log_manager_->record_operation(UserId{}, Privilege::GUEST, BehaviorType::SU, UserId("emp1"));
    log_manager_->record_operation(
        UserId("emp1"), Privilege::EMPLOYEE, BehaviorType::IMPORT, std::nullopt, Isbn("001"));
    log_manager_->record_finance(false, 4000, UserId("emp1"), Isbn("001"), 8);

    reset_runtime();

    log_manager_->record_operation(
        UserId("emp1"), Privilege::EMPLOYEE, BehaviorType::MODIFY, std::nullopt, Isbn("001"));
    log_manager_->record_finance(true, 6500, UserId("cust1"), Isbn("001"), 5);

    login_admin();

    const SystemLog system_log = log_manager_->show_log();
    ASSERT_EQ(system_log.operation_logs.size(), 3U);
    EXPECT_EQ(system_log.operation_logs[0].log_id, 1U);
    EXPECT_EQ(system_log.operation_logs[1].log_id, 2U);
    EXPECT_EQ(system_log.operation_logs[2].log_id, 3U);

    const FinanceReport finance_report = log_manager_->report_finance();
    EXPECT_EQ(finance_report.total_record_count, 2U);
    EXPECT_EQ(finance_report.total_income, 6500);
    EXPECT_EQ(finance_report.total_cost, 4000);
    EXPECT_EQ(finance_report.net_profit, 2500);
    EXPECT_EQ(finance_report.finance_logs[0].id, 1U);
    EXPECT_EQ(finance_report.finance_logs[1].id, 2U);

    const EmployeeReport employee_report = log_manager_->report_employee();
    EXPECT_EQ(employee_report.total_operation_count, 2U);
    ASSERT_EQ(employee_report.employees.size(), 1U);
    EXPECT_EQ(employee_report.employees[0].operator_id, UserId("emp1"));
    EXPECT_EQ(employee_report.employees[0].operation_count, 2U);

    // Verify both tables live under test_dir_ with exact 4 physical files.
    EXPECT_TRUE(fs::exists(test_dir_ / "log_finance_log.metadata"));
    EXPECT_TRUE(fs::exists(test_dir_ / "log_finance_log.data"));
    EXPECT_TRUE(fs::exists(test_dir_ / "log_operation_log.metadata"));
    EXPECT_TRUE(fs::exists(test_dir_ / "log_operation_log.data"));

    std::size_t file_count = 0;
    for (const auto& entry : fs::recursive_directory_iterator(test_dir_)) {
        if (entry.is_regular_file()) {
            ++file_count;
        }
    }
    EXPECT_EQ(file_count, 4U);
}

} // namespace bookstore
