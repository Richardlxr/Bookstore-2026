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

using bookstore::AccountManager;
using bookstore::BookStoreError;
using bookstore::LogManager;
using bookstore::Password;
using bookstore::Privilege;
using bookstore::SessionContext;
using bookstore::UserId;
using bookstore::UserName;

/**
 * @brief Unit test fixture for bookstore::AccountManager
 *
 * Each test uses an isolated temporary database.
 * reset_runtime() simulates a process restart while preserving
 * the existing database files.
 */
class AccountManagerTest : public ::testing::Test {
protected:
    fs::path test_dir_;
    std::string account_db_path_;
    std::string log_db_path_;

    std::unique_ptr<SessionContext> session_context_;
    std::unique_ptr<LogManager> log_manager_;
    std::unique_ptr<AccountManager> account_manager_;

    void reset_runtime() {
        account_manager_.reset();
        log_manager_.reset();
        session_context_.reset();

        session_context_ = std::make_unique<SessionContext>();

        log_manager_ = std::make_unique<LogManager>(log_db_path_, *session_context_);

        account_manager_ =
            std::make_unique<AccountManager>(account_db_path_, *session_context_, *log_manager_);
    }

    void SetUp() override {
        const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();

        const std::string test_name = info != nullptr ? info->name() : "default";

        test_dir_ = fs::temp_directory_path() / "bookstore_account_manager_test" / test_name;

        fs::remove_all(test_dir_);
        fs::create_directories(test_dir_);

        account_db_path_ = (test_dir_ / "accounts").string();
        log_db_path_ = (test_dir_ / "log").string();

        reset_runtime();
    }

    void TearDown() override {
        account_manager_.reset();
        log_manager_.reset();
        session_context_.reset();

        fs::remove_all(test_dir_);
    }
};

// ==================== Root Initialization ====================

TEST_F(AccountManagerTest, RootInitializationAndPersistence) {
    const UserId root("root");
    const Password default_passwd("sjtu");
    const Password new_passwd("new_password");

    // The root account should be created on first initialization.
    ASSERT_NO_THROW(account_manager_->su(root, default_passwd));

    EXPECT_EQ(session_context_->curr_privilege(), Privilege::ADMIN);

    // Change the root password.
    ASSERT_NO_THROW(account_manager_->change_password(root, new_passwd, default_passwd));

    ASSERT_NO_THROW(account_manager_->logout());

    // Simulate a process restart.
    reset_runtime();

    EXPECT_EQ(session_context_->curr_privilege(), Privilege::GUEST);

    // The root account should not be overwritten on restart.
    EXPECT_THROW(account_manager_->su(root, default_passwd), BookStoreError);

    ASSERT_NO_THROW(account_manager_->su(root, new_passwd));

    EXPECT_EQ(session_context_->curr_privilege(), Privilege::ADMIN);
}

// ==================== Register Account ====================

TEST_F(AccountManagerTest, RegisterAccount) {
    const UserId user_id("alice");
    const Password passwd("password");
    const UserName user_name("Alice");

    // Guest users can register customer accounts.
    ASSERT_NO_THROW(account_manager_->register_account(user_id, passwd, user_name));

    // Duplicate UserIds should be rejected.
    EXPECT_THROW(account_manager_->register_account(user_id, Password("another"), user_name),
                 BookStoreError);

    // Registration should not modify the session context.
    EXPECT_EQ(session_context_->curr_privilege(), Privilege::GUEST);

    // Registered accounts should have CUSTOMER privilege.
    ASSERT_NO_THROW(account_manager_->su(user_id, passwd));

    EXPECT_EQ(session_context_->curr_privilege(), Privilege::CUSTOMER);

    ASSERT_NO_THROW(account_manager_->logout());

    // Verify persistence.
    reset_runtime();

    // Duplicate registration should not overwrite the password.
    EXPECT_THROW(account_manager_->su(user_id, Password("another")), BookStoreError);

    ASSERT_NO_THROW(account_manager_->su(user_id, passwd));

    EXPECT_EQ(session_context_->curr_privilege(), Privilege::CUSTOMER);
}

// ==================== Su and Logout ====================

TEST_F(AccountManagerTest, SuAndLogout) {
    const UserId alice("alice");
    const UserId bob("bob");
    const Password passwd("password");

    ASSERT_NO_THROW(account_manager_->register_account(alice, passwd, UserName("Alice")));

    ASSERT_NO_THROW(account_manager_->register_account(bob, passwd, UserName("Bob")));

    // Nonexistent account.
    EXPECT_THROW(account_manager_->su(UserId("unknown"), passwd), BookStoreError);

    // Incorrect password.
    EXPECT_THROW(account_manager_->su(alice, Password("wrong")), BookStoreError);

    // Guest users cannot log in without a password.
    EXPECT_THROW(account_manager_->su(alice, std::nullopt), BookStoreError);

    EXPECT_EQ(session_context_->curr_privilege(), Privilege::GUEST);

    // Normal password login.
    ASSERT_NO_THROW(account_manager_->su(alice, passwd));

    EXPECT_EQ(session_context_->curr_privilege(), Privilege::CUSTOMER);

    // Equal-privilege accounts cannot use passwordless login.
    EXPECT_THROW(account_manager_->su(bob, std::nullopt), BookStoreError);

    // Repeated login of the same account is allowed.
    ASSERT_NO_THROW(account_manager_->su(alice, passwd));

    ASSERT_NO_THROW(account_manager_->logout());

    EXPECT_EQ(session_context_->curr_privilege(), Privilege::CUSTOMER);

    ASSERT_NO_THROW(account_manager_->logout());

    EXPECT_EQ(session_context_->curr_privilege(), Privilege::GUEST);

    // Logout with an empty session stack.
    EXPECT_THROW(account_manager_->logout(), BookStoreError);

    // Create an administrator session directly to isolate this
    // test from root account initialization.
    session_context_->log_in(UserId("test_admin"), Privilege::ADMIN);

    // Higher-privilege users still fail if an explicit wrong password is supplied.
    EXPECT_THROW(account_manager_->su(alice, Password("wrong")), BookStoreError);
    EXPECT_EQ(session_context_->curr_privilege(), Privilege::ADMIN);

    // Higher-privilege users can log in to lower-privilege
    // accounts without providing a password.
    ASSERT_NO_THROW(account_manager_->su(alice, std::nullopt));

    EXPECT_EQ(session_context_->curr_privilege(), Privilege::CUSTOMER);

    // Logout should restore the previous session.
    ASSERT_NO_THROW(account_manager_->logout());

    EXPECT_EQ(session_context_->curr_privilege(), Privilege::ADMIN);

    ASSERT_NO_THROW(account_manager_->logout());

    EXPECT_EQ(session_context_->curr_privilege(), Privilege::GUEST);
}

// ==================== Change Password ====================

TEST_F(AccountManagerTest, ChangePassword) {
    const UserId user_id("alice");
    const Password old_passwd("old_password");
    const Password new_passwd("new_password");
    const Password admin_passwd("admin_password");

    ASSERT_NO_THROW(account_manager_->register_account(user_id, old_passwd, UserName("Alice")));

    // Guest users ({0}) cannot change passwords even with the correct current password.
    EXPECT_THROW(account_manager_->change_password(user_id, new_passwd, old_passwd),
                 BookStoreError);

    ASSERT_NO_THROW(account_manager_->su(user_id, old_passwd));

    // Nonexistent account.
    EXPECT_THROW(account_manager_->change_password(UserId("unknown"), new_passwd, old_passwd),
                 BookStoreError);

    // Incorrect current password.
    EXPECT_THROW(account_manager_->change_password(user_id, new_passwd, Password("wrong")),
                 BookStoreError);

    // Customers cannot omit the current password.
    EXPECT_THROW(account_manager_->change_password(user_id, new_passwd, std::nullopt),
                 BookStoreError);

    // Change password with the correct current password.
    ASSERT_NO_THROW(account_manager_->change_password(user_id, new_passwd, old_passwd));

    ASSERT_NO_THROW(account_manager_->logout());

    // The old password should no longer work.
    EXPECT_THROW(account_manager_->su(user_id, old_passwd), BookStoreError);

    // The new password should work.
    ASSERT_NO_THROW(account_manager_->su(user_id, new_passwd));
    ASSERT_NO_THROW(account_manager_->logout());

    // Employees cannot bypass the current password.
    session_context_->log_in(UserId("test_employee"), Privilege::EMPLOYEE);

    EXPECT_THROW(account_manager_->change_password(user_id, admin_passwd, std::nullopt),
                 BookStoreError);

    ASSERT_NO_THROW(account_manager_->logout());

    // Administrators can bypass the current password.
    session_context_->log_in(UserId("test_admin"), Privilege::ADMIN);

    // Administrators still fail if an explicit wrong current password is supplied.
    EXPECT_THROW(account_manager_->change_password(user_id, admin_passwd, Password("wrong")),
                 BookStoreError);

    // Administrators can bypass the current password for any existing account, including root.
    ASSERT_NO_THROW(account_manager_->change_password(user_id, admin_passwd, std::nullopt));
    ASSERT_NO_THROW(
        account_manager_->change_password(UserId("root"), Password("root_new"), std::nullopt));

    ASSERT_NO_THROW(account_manager_->logout());

    EXPECT_THROW(account_manager_->su(UserId("root"), Password("sjtu")), BookStoreError);
    ASSERT_NO_THROW(account_manager_->su(UserId("root"), Password("root_new")));
    ASSERT_NO_THROW(account_manager_->logout());

    EXPECT_THROW(account_manager_->su(user_id, new_passwd), BookStoreError);

    ASSERT_NO_THROW(account_manager_->su(user_id, admin_passwd));
    ASSERT_NO_THROW(account_manager_->logout());

    // Verify password persistence.
    reset_runtime();

    EXPECT_THROW(account_manager_->su(user_id, new_passwd), BookStoreError);

    ASSERT_NO_THROW(account_manager_->su(user_id, admin_passwd));
}

// ==================== User Add ====================

TEST_F(AccountManagerTest, UserAdd) {
    const UserId employee("employee");
    const UserId customer("customer");
    const UserId another("another");

    const Password passwd("password");
    const UserName user_name("User");

    // Guests cannot use user_add.
    EXPECT_THROW(account_manager_->user_add(customer, passwd, Privilege::CUSTOMER, user_name),
                 BookStoreError);

    session_context_->log_in(UserId("test_customer"), Privilege::CUSTOMER);

    // Customers cannot use user_add.
    EXPECT_THROW(account_manager_->user_add(customer, passwd, Privilege::CUSTOMER, user_name),
                 BookStoreError);

    ASSERT_NO_THROW(account_manager_->logout());

    session_context_->log_in(UserId("test_admin"), Privilege::ADMIN);

    // Administrators can create employees.
    ASSERT_NO_THROW(account_manager_->user_add(employee, passwd, Privilege::EMPLOYEE, user_name));

    // Administrators can create customers.
    ASSERT_NO_THROW(account_manager_->user_add(customer, passwd, Privilege::CUSTOMER, user_name));

    // Administrators cannot create accounts with equal privilege.
    EXPECT_THROW(account_manager_->user_add(another, passwd, Privilege::ADMIN, user_name),
                 BookStoreError);

    // Duplicate UserIds should be rejected.
    EXPECT_THROW(account_manager_->user_add(employee, passwd, Privilege::CUSTOMER, user_name),
                 BookStoreError);

    // Verify employee privilege.
    ASSERT_NO_THROW(account_manager_->su(employee, passwd));

    EXPECT_EQ(session_context_->curr_privilege(), Privilege::EMPLOYEE);

    // Employees cannot create administrators.
    EXPECT_THROW(account_manager_->user_add(another, passwd, Privilege::ADMIN, user_name),
                 BookStoreError);

    // Employees cannot create other employees.
    EXPECT_THROW(account_manager_->user_add(another, passwd, Privilege::EMPLOYEE, user_name),
                 BookStoreError);

    // Employees can create customers.
    ASSERT_NO_THROW(account_manager_->user_add(another, passwd, Privilege::CUSTOMER, user_name));

    ASSERT_NO_THROW(account_manager_->su(another, passwd));

    EXPECT_EQ(session_context_->curr_privilege(), Privilege::CUSTOMER);

    ASSERT_NO_THROW(account_manager_->logout());
    ASSERT_NO_THROW(account_manager_->logout());

    // Verify the customer created by the administrator.
    ASSERT_NO_THROW(account_manager_->su(customer, passwd));

    EXPECT_EQ(session_context_->curr_privilege(), Privilege::CUSTOMER);

    // Verify persistence of accounts created by user_add.
    reset_runtime();

    ASSERT_NO_THROW(account_manager_->su(employee, passwd));

    EXPECT_EQ(session_context_->curr_privilege(), Privilege::EMPLOYEE);

    ASSERT_NO_THROW(account_manager_->logout());

    ASSERT_NO_THROW(account_manager_->su(another, passwd));

    EXPECT_EQ(session_context_->curr_privilege(), Privilege::CUSTOMER);
}

// ==================== Delete Account ====================

TEST_F(AccountManagerTest, DeleteAccount) {
    const UserId alice("alice");
    const UserId bob("bob");
    const UserId charlie("charlie");
    const UserId david("david");
    const Password passwd("password");

    ASSERT_NO_THROW(account_manager_->register_account(alice, passwd, UserName("Alice")));

    ASSERT_NO_THROW(account_manager_->register_account(bob, passwd, UserName("Bob")));

    ASSERT_NO_THROW(account_manager_->register_account(charlie, passwd, UserName("Charlie")));

    ASSERT_NO_THROW(account_manager_->register_account(david, passwd, UserName("David")));

    // Guests cannot delete accounts.
    EXPECT_THROW(account_manager_->delete_account(charlie), BookStoreError);

    session_context_->log_in(UserId("test_employee"), Privilege::EMPLOYEE);

    // Employees cannot delete accounts.
    EXPECT_THROW(account_manager_->delete_account(david), BookStoreError);

    ASSERT_NO_THROW(account_manager_->logout());

    // Alice is currently logged in.
    ASSERT_NO_THROW(account_manager_->su(alice, passwd));

    session_context_->log_in(UserId("test_admin"), Privilege::ADMIN);

    // Nonexistent accounts cannot be deleted.
    EXPECT_THROW(account_manager_->delete_account(UserId("unknown")), BookStoreError);

    // Logged-in accounts cannot be deleted, even when they
    // are not at the top of the session stack.
    EXPECT_THROW(account_manager_->delete_account(alice), BookStoreError);

    // Offline accounts can be deleted.
    ASSERT_NO_THROW(account_manager_->delete_account(bob));

    // Deleted accounts cannot log in.
    EXPECT_THROW(account_manager_->su(bob, passwd), BookStoreError);

    // Repeated deletion should be rejected.
    EXPECT_THROW(account_manager_->delete_account(bob), BookStoreError);

    // Logout administrator and Alice.
    ASSERT_NO_THROW(account_manager_->logout());
    ASSERT_NO_THROW(account_manager_->logout());

    session_context_->log_in(UserId("test_admin"), Privilege::ADMIN);

    // Alice can now be deleted.
    ASSERT_NO_THROW(account_manager_->delete_account(alice));

    EXPECT_THROW(account_manager_->su(alice, passwd), BookStoreError);

    // Verify persistence of deletion.
    reset_runtime();

    EXPECT_THROW(account_manager_->su(alice, passwd), BookStoreError);

    EXPECT_THROW(account_manager_->su(bob, passwd), BookStoreError);

    // Accounts involved in rejected deletions should still exist.
    ASSERT_NO_THROW(account_manager_->su(charlie, passwd));
    ASSERT_NO_THROW(account_manager_->logout());

    ASSERT_NO_THROW(account_manager_->su(david, passwd));
}

// ==================== List Accounts ====================

TEST_F(AccountManagerTest, ListAccounts) {
    const UserId root("root");
    const UserId zoe("zoe");
    const UserId alice("alice");
    const UserId bob("bob");
    const Password passwd("password");
    const Password updated_passwd("updated_pw");

    // Guests ({0}) cannot list accounts.
    EXPECT_THROW((void)account_manager_->list_accounts(), BookStoreError);

    ASSERT_NO_THROW(account_manager_->register_account(zoe, passwd, UserName("Zoe")));
    ASSERT_NO_THROW(account_manager_->su(zoe, passwd));

    // Customers ({1}) cannot list accounts.
    EXPECT_THROW((void)account_manager_->list_accounts(), BookStoreError);
    ASSERT_NO_THROW(account_manager_->logout());

    // Employees ({3}) cannot list accounts.
    session_context_->log_in(UserId("test_employee"), Privilege::EMPLOYEE);
    EXPECT_THROW((void)account_manager_->list_accounts(), BookStoreError);
    ASSERT_NO_THROW(account_manager_->logout());

    // Administrators ({7}) can list accounts ordered by UserId ascending.
    ASSERT_NO_THROW(account_manager_->su(root, Password("sjtu")));
    ASSERT_NO_THROW(account_manager_->user_add(bob, passwd, Privilege::EMPLOYEE, UserName("Bob")));
    ASSERT_NO_THROW(
        account_manager_->user_add(alice, passwd, Privilege::CUSTOMER, UserName("Alice")));

    const auto accounts = account_manager_->list_accounts();
    ASSERT_EQ(accounts.size(), 4U);

    EXPECT_EQ(accounts[0].user_id, alice);
    EXPECT_EQ(accounts[0].user_name, UserName("Alice"));
    EXPECT_EQ(accounts[0].privilege, Privilege::CUSTOMER);

    EXPECT_EQ(accounts[1].user_id, bob);
    EXPECT_EQ(accounts[1].user_name, UserName("Bob"));
    EXPECT_EQ(accounts[1].privilege, Privilege::EMPLOYEE);

    EXPECT_EQ(accounts[2].user_id, root);
    EXPECT_EQ(accounts[2].user_name, UserName("root"));
    EXPECT_EQ(accounts[2].privilege, Privilege::ADMIN);

    EXPECT_EQ(accounts[3].user_id, zoe);
    EXPECT_EQ(accounts[3].user_name, UserName("Zoe"));
    EXPECT_EQ(accounts[3].privilege, Privilege::CUSTOMER);

    // Updates and deletions are reflected in subsequent listings and across restarts.
    ASSERT_NO_THROW(account_manager_->change_password(alice, updated_passwd, std::nullopt));
    ASSERT_NO_THROW(account_manager_->delete_account(zoe));
    ASSERT_NO_THROW(account_manager_->logout());

    reset_runtime();

    ASSERT_NO_THROW(account_manager_->su(root, Password("sjtu")));
    const auto persisted = account_manager_->list_accounts();
    ASSERT_EQ(persisted.size(), 3U);

    EXPECT_EQ(persisted[0].user_id, alice);
    EXPECT_EQ(persisted[0].password, updated_passwd);
    EXPECT_EQ(persisted[1].user_id, bob);
    EXPECT_EQ(persisted[2].user_id, root);
}