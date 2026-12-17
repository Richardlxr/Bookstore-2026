#include "bookstore/account_manager.h"
#include "bookstore/session_context.h"
#include "bookstore/types.h"
#include "error/error.h"

namespace bookstore {

AccountManager::AccountManager(const std::string& logic_path,
                               SessionContext& session_context,
                               LogManager& log_manager)
    : logic_path_(logic_path), account_db_(logic_path), session_context_(session_context),
      log_manager_(log_manager) {
    if (account_db_.size() == 0) {
        AccountRecord new_account{};
        UserId user_id("root");
        Password passwd("sjtu");
        UserName user_name("root");
        new_account.user_id = user_id;
        new_account.password = passwd;
        new_account.user_name = user_name;
        new_account.privilege = Privilege::ADMIN;

        account_db_.insert({user_id, new_account});
    }
}

void AccountManager::su(const UserId& user_id, std::optional<Password> password) {
    const auto account = account_db_.find(user_id);

    if (account.empty() || account.size() > 1) {
        throw BookStoreError("UserId doesn't exist");
    }

    if (!password.has_value()) {
        if (account[0].privilege >= session_context_.curr_privilege()) {
            throw BookStoreError("Privilege too low");
        }
        session_context_.log_in(user_id, account[0].privilege);
        return;
    }

    if (password.value() != account[0].password) {
        throw BookStoreError("Wrong password");
    }

    session_context_.log_in(user_id, account[0].privilege);
}

void AccountManager::logout() {
    try {
        session_context_.pop_session();
    } catch (BookStoreError& e) {
        throw e;
    }
}

void AccountManager::register_account(const UserId& user_id,
                                      const Password& passwd,
                                      const UserName& user_name) {

    const auto account = account_db_.find(user_id);

    if (!account.empty()) {
        throw BookStoreError("UserId already exists");
    }

    AccountRecord new_account{};
    new_account.user_id = user_id;
    new_account.password = passwd;
    new_account.user_name = user_name;
    new_account.privilege = Privilege::CUSTOMER;

    account_db_.insert({user_id, new_account});
}

void AccountManager::change_password(const UserId& user_id,
                                     const Password& new_passwd,
                                     const std::optional<Password>& curr_passwd) {
    session_context_.require_privilige(Privilege::CUSTOMER);
    const auto account = account_db_.find(user_id);

    if (account.empty() || account.size() > 1) {
        throw BookStoreError("UserId doesn't exist");
    }

    if (!curr_passwd.has_value()) {
        if (session_context_.curr_privilege() != Privilege::ADMIN ||
            (session_context_.curr_privilege() != Privilege::ADMIN &&
             account[0].privilege >= session_context_.curr_privilege())) {
            throw BookStoreError("Privilege too low");
        }
    }

    if (curr_passwd.has_value() && curr_passwd.value() != account[0].password) {
        throw BookStoreError("Wrong password");
    }

    AccountRecord new_record = account[0];
    new_record.password = new_passwd;

    account_db_.modify({user_id, account[0]}, {user_id, new_record});
}

void AccountManager::user_add(const UserId& user_id,
                              const Password& passwd,
                              const Privilege privilege,
                              const UserName& user_name) {
    const auto account = account_db_.find(user_id);

    if (!account.empty()) {
        throw BookStoreError("UserId already exists");
    }
    if (privilege >= session_context_.curr_privilege() ||
        session_context_.curr_privilege() < Privilege::EMPLOYEE) {
        throw BookStoreError("Privilege too low");
    }

    AccountRecord new_account{};
    new_account.user_id = user_id;
    new_account.password = passwd;
    new_account.user_name = user_name;
    new_account.privilege = privilege;

    account_db_.insert({user_id, new_account});
}

void AccountManager::delete_account(const UserId& user_id) {
    if (session_context_.curr_privilege() != Privilege::ADMIN) {
        throw BookStoreError("Privilege too low");
    }

    if (session_context_.is_logged_in(user_id)) {
        throw BookStoreError("This accout is currently logged in");
    }

    const auto account = account_db_.find(user_id);

    if (account.empty()) {
        throw BookStoreError("UserId doesn't exist");
    }

    account_db_.erase({user_id, account[0]});
}

} // namespace bookstore
