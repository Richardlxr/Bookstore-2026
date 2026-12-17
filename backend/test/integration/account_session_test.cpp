#include "bookstore/account_manager.h"
#include "bookstore/log_manager.h"
#include "bookstore/session_context.h"
#include "bookstore/types.h"
#include "error/error.h"

#include <filesystem>
#include <gtest/gtest.h>
#include <memory>
#include <optional>
#include <string>

namespace fs = std::filesystem;

/**
 * @brief Integration test fixture for AccountManager + SessionContext workflows
 *
 * Wires AccountManager, SessionContext, and LogManager against an isolated
 * temporary directory to test multi-step cross-module state transitions and
 * cross-restart persistence.
 */
class AccountSessionIntegrationTest : public ::testing::Test {
protected:
    fs::path test_dir_;
    std::string account_db_path_;
    std::string finance_db_path_;
    std::string operation_db_path_;

    std::unique_ptr<bookstore::SessionContext> session_context_;
    std::unique_ptr<bookstore::LogManager> log_manager_;
    std::unique_ptr<bookstore::AccountManager> account_manager_;

    /**
     * @brief Destroy and recreate runtime components while preserving disk files
     */
    void reset_runtime() {
        account_manager_.reset();
        log_manager_.reset();
        session_context_.reset();

        session_context_ = std::make_unique<bookstore::SessionContext>();

        log_manager_ = std::make_unique<bookstore::LogManager>(
            finance_db_path_, operation_db_path_, *session_context_);

        account_manager_ = std::make_unique<bookstore::AccountManager>(
            account_db_path_, *session_context_, *log_manager_);
    }

    void SetUp() override {
        const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();

        const std::string test_name = info != nullptr ? info->name() : "default";

        test_dir_ =
            fs::temp_directory_path() / "bookstore_account_session_integration_test" / test_name;

        fs::remove_all(test_dir_);
        fs::create_directories(test_dir_);

        account_db_path_ = (test_dir_ / "accounts").string();
        finance_db_path_ = (test_dir_ / "finance").string();
        operation_db_path_ = (test_dir_ / "operation").string();

        reset_runtime();
    }

    void TearDown() override {
        account_manager_.reset();
        log_manager_.reset();
        session_context_.reset();

        fs::remove_all(test_dir_);
    }
};

// ==================== Nested Session Workflow ====================

TEST_F(AccountSessionIntegrationTest, NestedLoginStackAndSelectionIsolation) {
    using namespace bookstore;

    const UserId root("root");
    const UserId alice("alice");
    const UserId bob("bob");

    const Password root_password("sjtu");
    const Password alice_password("alice123");
    const Password bob_password("bob123");

    const Isbn isbn_root("ISBN001");
    const Isbn isbn_alice("ISBN002");
    const Isbn isbn_bob("ISBN003");
    const Isbn isbn_alice_nested("ISBN004");

    ASSERT_NO_THROW(account_manager_->register_account(alice, alice_password, UserName("Alice")));

    ASSERT_NO_THROW(account_manager_->register_account(bob, bob_password, UserName("Bob")));

    EXPECT_EQ(session_context_->curr_privilege(), Privilege::GUEST);
    EXPECT_FALSE(session_context_->curr_user_id().has_value());
    EXPECT_FALSE(session_context_->curr_isbn().has_value());

    ASSERT_NO_THROW(account_manager_->su(root, root_password));

    EXPECT_EQ(session_context_->curr_user_id(), root);
    EXPECT_EQ(session_context_->curr_privilege(), Privilege::ADMIN);

    ASSERT_NO_THROW(session_context_->select_book(isbn_root));

    EXPECT_EQ(session_context_->curr_isbn(), isbn_root);

    ASSERT_NO_THROW(account_manager_->su(alice, alice_password));

    EXPECT_EQ(session_context_->curr_user_id(), alice);
    EXPECT_EQ(session_context_->curr_privilege(), Privilege::CUSTOMER);
    EXPECT_FALSE(session_context_->curr_isbn().has_value());

    EXPECT_TRUE(session_context_->is_logged_in(root));
    EXPECT_TRUE(session_context_->is_logged_in(alice));

    ASSERT_NO_THROW(session_context_->select_book(isbn_alice));

    ASSERT_NO_THROW(account_manager_->su(alice, alice_password));

    EXPECT_EQ(session_context_->curr_user_id(), alice);
    EXPECT_FALSE(session_context_->curr_isbn().has_value());

    ASSERT_NO_THROW(session_context_->select_book(isbn_alice_nested));

    EXPECT_EQ(session_context_->curr_isbn(), isbn_alice_nested);

    ASSERT_NO_THROW(account_manager_->su(bob, bob_password));

    EXPECT_EQ(session_context_->curr_user_id(), bob);
    EXPECT_EQ(session_context_->curr_privilege(), Privilege::CUSTOMER);
    EXPECT_FALSE(session_context_->curr_isbn().has_value());

    ASSERT_NO_THROW(session_context_->select_book(isbn_bob));

    EXPECT_EQ(session_context_->curr_isbn(), isbn_bob);

    EXPECT_TRUE(session_context_->is_logged_in(root));
    EXPECT_TRUE(session_context_->is_logged_in(alice));
    EXPECT_TRUE(session_context_->is_logged_in(bob));

    ASSERT_NO_THROW(account_manager_->logout());

    EXPECT_EQ(session_context_->curr_user_id(), alice);
    EXPECT_EQ(session_context_->curr_isbn(), isbn_alice_nested);

    EXPECT_FALSE(session_context_->is_logged_in(bob));
    EXPECT_TRUE(session_context_->is_logged_in(alice));

    ASSERT_NO_THROW(account_manager_->logout());

    EXPECT_EQ(session_context_->curr_user_id(), alice);
    EXPECT_EQ(session_context_->curr_isbn(), isbn_alice);

    EXPECT_TRUE(session_context_->is_logged_in(alice));

    ASSERT_NO_THROW(account_manager_->logout());

    EXPECT_EQ(session_context_->curr_user_id(), root);
    EXPECT_EQ(session_context_->curr_privilege(), Privilege::ADMIN);
    EXPECT_EQ(session_context_->curr_isbn(), isbn_root);

    EXPECT_FALSE(session_context_->is_logged_in(alice));
    EXPECT_TRUE(session_context_->is_logged_in(root));

    ASSERT_NO_THROW(account_manager_->logout());

    EXPECT_EQ(session_context_->curr_privilege(), Privilege::GUEST);
    EXPECT_FALSE(session_context_->curr_user_id().has_value());
    EXPECT_FALSE(session_context_->curr_isbn().has_value());

    EXPECT_FALSE(session_context_->is_logged_in(root));
    EXPECT_FALSE(session_context_->is_logged_in(alice));
    EXPECT_FALSE(session_context_->is_logged_in(bob));
}

// ==================== Privilege Hierarchy Workflow ====================

TEST_F(AccountSessionIntegrationTest, PrivilegeHierarchyAndOnlineDeleteGuard) {
    using namespace bookstore;

    const UserId root("root");
    const UserId employee("employee");
    const UserId customer("customer");
    const UserId another_employee("employee2");
    const UserId another_admin("admin2");

    const Password root_password("sjtu");
    const Password employee_password("emp123");
    const Password customer_password("cus123");

    EXPECT_THROW(account_manager_->user_add(
                     employee, employee_password, Privilege::EMPLOYEE, UserName("Employee")),
                 BookStoreError);

    ASSERT_NO_THROW(account_manager_->su(root, root_password));

    ASSERT_NO_THROW(account_manager_->user_add(
        employee, employee_password, Privilege::EMPLOYEE, UserName("Employee")));

    EXPECT_THROW(account_manager_->user_add(
                     another_admin, Password("admin123"), Privilege::ADMIN, UserName("Admin")),
                 BookStoreError);

    ASSERT_NO_THROW(account_manager_->su(employee, std::nullopt));

    EXPECT_EQ(session_context_->curr_user_id(), employee);
    EXPECT_EQ(session_context_->curr_privilege(), Privilege::EMPLOYEE);

    ASSERT_NO_THROW(account_manager_->user_add(
        customer, customer_password, Privilege::CUSTOMER, UserName("Customer")));

    EXPECT_THROW(
        account_manager_->user_add(
            another_employee, Password("emp456"), Privilege::EMPLOYEE, UserName("Employee2")),
        BookStoreError);

    EXPECT_THROW(account_manager_->su(root, std::nullopt), BookStoreError);

    EXPECT_EQ(session_context_->curr_user_id(), employee);
    EXPECT_EQ(session_context_->curr_privilege(), Privilege::EMPLOYEE);

    ASSERT_NO_THROW(account_manager_->su(customer, std::nullopt));

    EXPECT_EQ(session_context_->curr_user_id(), customer);
    EXPECT_EQ(session_context_->curr_privilege(), Privilege::CUSTOMER);

    EXPECT_THROW(account_manager_->su(customer, std::nullopt), BookStoreError);

    EXPECT_THROW(
        account_manager_->user_add(
            UserId("customer2"), Password("cus456"), Privilege::CUSTOMER, UserName("Customer2")),
        BookStoreError);

    ASSERT_NO_THROW(account_manager_->su(root, root_password));

    EXPECT_EQ(session_context_->curr_privilege(), Privilege::ADMIN);

    EXPECT_TRUE(session_context_->is_logged_in(employee));
    EXPECT_TRUE(session_context_->is_logged_in(customer));

    EXPECT_THROW(account_manager_->delete_account(employee), BookStoreError);

    EXPECT_THROW(account_manager_->delete_account(customer), BookStoreError);

    ASSERT_NO_THROW(account_manager_->logout());
    ASSERT_NO_THROW(account_manager_->logout());
    ASSERT_NO_THROW(account_manager_->logout());

    EXPECT_EQ(session_context_->curr_user_id(), root);
    EXPECT_EQ(session_context_->curr_privilege(), Privilege::ADMIN);

    EXPECT_FALSE(session_context_->is_logged_in(employee));
    EXPECT_FALSE(session_context_->is_logged_in(customer));

    ASSERT_NO_THROW(account_manager_->delete_account(employee));
    ASSERT_NO_THROW(account_manager_->delete_account(customer));

    EXPECT_THROW(account_manager_->su(employee, employee_password), BookStoreError);

    EXPECT_THROW(account_manager_->su(customer, customer_password), BookStoreError);

    EXPECT_EQ(session_context_->curr_user_id(), root);
    EXPECT_EQ(session_context_->curr_privilege(), Privilege::ADMIN);

    ASSERT_NO_THROW(account_manager_->logout());

    EXPECT_EQ(session_context_->curr_privilege(), Privilege::GUEST);
}

// ==================== Persistence Workflow ====================

TEST_F(AccountSessionIntegrationTest, CrossRestartSessionResetAndAccountPersistence) {
    using namespace bookstore;

    const UserId root("root");
    const UserId alice("alice");
    const UserId employee("employee");

    const Password root_password("sjtu");
    const Password old_password("alice123");
    const Password new_password("alice456");
    const Password employee_password("emp123");

    const Isbn isbn("ISBN001");

    ASSERT_NO_THROW(account_manager_->register_account(alice, old_password, UserName("Alice")));

    ASSERT_NO_THROW(account_manager_->su(root, root_password));

    ASSERT_NO_THROW(account_manager_->user_add(
        employee, employee_password, Privilege::EMPLOYEE, UserName("Employee")));

    ASSERT_NO_THROW(account_manager_->su(alice, old_password));

    ASSERT_NO_THROW(account_manager_->change_password(alice, new_password, old_password));

    ASSERT_NO_THROW(account_manager_->su(employee, employee_password));

    ASSERT_NO_THROW(session_context_->select_book(isbn));

    EXPECT_EQ(session_context_->curr_user_id(), employee);
    EXPECT_EQ(session_context_->curr_privilege(), Privilege::EMPLOYEE);
    EXPECT_EQ(session_context_->curr_isbn(), isbn);

    EXPECT_TRUE(session_context_->is_logged_in(root));
    EXPECT_TRUE(session_context_->is_logged_in(alice));
    EXPECT_TRUE(session_context_->is_logged_in(employee));

    reset_runtime();

    EXPECT_EQ(session_context_->curr_privilege(), Privilege::GUEST);
    EXPECT_FALSE(session_context_->curr_user_id().has_value());
    EXPECT_FALSE(session_context_->curr_isbn().has_value());

    EXPECT_FALSE(session_context_->is_logged_in(root));
    EXPECT_FALSE(session_context_->is_logged_in(alice));
    EXPECT_FALSE(session_context_->is_logged_in(employee));

    EXPECT_THROW(account_manager_->logout(), BookStoreError);

    EXPECT_THROW(account_manager_->su(alice, old_password), BookStoreError);

    EXPECT_EQ(session_context_->curr_privilege(), Privilege::GUEST);

    ASSERT_NO_THROW(account_manager_->su(alice, new_password));

    EXPECT_EQ(session_context_->curr_user_id(), alice);
    EXPECT_EQ(session_context_->curr_privilege(), Privilege::CUSTOMER);

    ASSERT_NO_THROW(account_manager_->logout());

    ASSERT_NO_THROW(account_manager_->su(employee, employee_password));

    EXPECT_EQ(session_context_->curr_user_id(), employee);
    EXPECT_EQ(session_context_->curr_privilege(), Privilege::EMPLOYEE);

    ASSERT_NO_THROW(account_manager_->logout());

    ASSERT_NO_THROW(account_manager_->su(root, root_password));

    EXPECT_EQ(session_context_->curr_user_id(), root);
    EXPECT_EQ(session_context_->curr_privilege(), Privilege::ADMIN);

    ASSERT_NO_THROW(account_manager_->delete_account(employee));

    reset_runtime();

    EXPECT_THROW(account_manager_->su(employee, employee_password), BookStoreError);

    ASSERT_NO_THROW(account_manager_->su(alice, new_password));

    EXPECT_EQ(session_context_->curr_user_id(), alice);
    EXPECT_EQ(session_context_->curr_privilege(), Privilege::CUSTOMER);

    ASSERT_NO_THROW(account_manager_->logout());
}