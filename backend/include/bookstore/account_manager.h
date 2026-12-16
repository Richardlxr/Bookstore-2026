#pragma once

#include "bookstore/types.h"
#include <optional>
#include <string>

namespace bookstore {
class SessionContext;
class LogManager;
class AccountManager {
private:
    std::string logic_path_;
    AccountDatabase account_db_;
    SessionContext& session_context_;
    LogManager& log_manager_;

public:
    explicit AccountManager(const std::string& logic_path,
                            SessionContext& session_context,
                            LogManager& log_manager);

    void su(const UserId& user_id, std::optional<Password> password);

    void logout();

    void register_account(const UserId& user_id, const Password& passwd, const UserName& user_name);

    void change_password(const UserId& user_id,
                         const Password& new_passwd,
                         const std::optional<Password>& curr_passwd);

    void user_add(const UserId& user_id,
                  const Password& passwd,
                  const Privilege privilege,
                  const UserName& user_name);

    void delete_account(const UserId& user_id);
};
} // namespace bookstore
