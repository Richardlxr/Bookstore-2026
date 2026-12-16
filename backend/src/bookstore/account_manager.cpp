#include "bookstore/account_manager.h"

namespace bookstore {

AccountManager::AccountManager(const std::string& logic_path,
                               SessionContext& session_context,
                               LogManager& log_manager)
    : logic_path_(logic_path), account_db_(logic_path), session_context_(session_context),
      log_manager_(log_manager) {}

void AccountManager::su(const UserId& user_id, std::optional<Password> password) {}

void AccountManager::logout() {}

void AccountManager::register_account(const UserId& user_id,
                                      const Password& passwd,
                                      const UserName& user_name) {}

void AccountManager::change_password(const UserId& user_id,
                                     const Password& new_passwd,
                                     const std::optional<Password>& curr_passwd) {}

void AccountManager::user_add(const UserId& user_id,
                              const Password& passwd,
                              const Privilege privilege,
                              const UserName& user_name) {}

void AccountManager::delete_account(const UserId& user_id) {}

} // namespace bookstore
