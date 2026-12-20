#pragma once

#include "bookstore/types.h"
#include <optional>
#include <string>
#include <vector>

namespace bookstore {
class SessionContext;
class LogManager;

/**
 * @brief Domain manager for persistent user accounts and authentication operations
 *
 * Manages the disk-backed account database (including initial root account creation),
 * enforces privilege and password rules, and delegates active session state to SessionContext.
 */
class AccountManager {
private:
    std::string logic_path_;
    AccountDatabase account_db_;
    SessionContext& session_context_;
    LogManager& log_manager_;

public:
    /**
     * @brief Construct an AccountManager and initialize the default root account if absent
     *
     * @param logic_path Logical path prefix for the account database files
     * @param session_context Reference to the active login session stack
     * @param log_manager Reference to the logging subsystem
     */
    explicit AccountManager(const std::string& logic_path,
                            SessionContext& session_context,
                            LogManager& log_manager);

    /**
     * @brief Authenticate an account and push a new session onto the login stack ({0})
     *
     * @param user_id Target account user ID
     * @param password Account password (std::nullopt if omitted when current privilege exceeds target privilege)
     * @throws bookstore::BookStoreError if the account does not exist or authentication fails
     */
    void su(const UserId& user_id, std::optional<Password> password);

    /**
     * @brief Pop the current login session from the session stack ({1})
     *
     * @throws bookstore::BookStoreError if no account is currently logged in
     */
    void logout();

    /**
     * @brief Register a new customer account with Privilege::CUSTOMER ({0})
     *
     * @param user_id Unique user ID for the new account
     * @param passwd Password for the new account
     * @param user_name Display username for the new account
     * @throws bookstore::BookStoreError if user_id already exists
     */
    void register_account(const UserId& user_id, const Password& passwd, const UserName& user_name);

    /**
     * @brief Change the password of an existing account ({1})
     *
     * @param user_id Target account user ID
     * @param new_passwd New password to set
     * @param curr_passwd Current password (std::nullopt only permitted for Privilege::ADMIN)
     * @throws bookstore::BookStoreError if privilege check fails, account is missing, or password mismatches
     */
    void change_password(const UserId& user_id,
                         const Password& new_passwd,
                         const std::optional<Password>& curr_passwd);

    /**
     * @brief Create a new account with privilege strictly lower than the current session ({3})
     *
     * @param user_id Unique user ID for the new account
     * @param passwd Password for the new account
     * @param privilege Privilege level assigned to the new account
     * @param user_name Display username for the new account
     * @throws bookstore::BookStoreError if privilege check fails, target privilege is not lower, or user_id exists
     */
    void user_add(const UserId& user_id,
                  const Password& passwd,
                  const Privilege privilege,
                  const UserName& user_name);

    /**
     * @brief Delete an existing account that is not currently logged in ({7})
     *
     * @param user_id User ID of the account to remove
     * @throws bookstore::BookStoreError if privilege check fails, account is missing, or account is logged in
     */
    void delete_account(const UserId& user_id);

    /**
     * @brief List all persistent account records ordered by user ID ascending ({7})
     *
     * @return Vector of all AccountRecord entries stored in AccountDatabase
     * @throws bookstore::BookStoreError if current privilege is lower than Privilege::ADMIN
     */
    std::vector<AccountRecord> list_accounts();
};
} // namespace bookstore
