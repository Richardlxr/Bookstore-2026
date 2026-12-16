#pragma once

#include "bookstore/types.h"
#include <optional>
#include <vector>
namespace bookstore {

class SessionContext {
private:
    std::vector<Session> session_context_;

public:
    explicit SessionContext();

    SessionContext(const SessionContext& other) = delete;

    SessionContext& operator=(const SessionContext& other) = delete;

    SessionContext(const SessionContext&& other) = delete;

    SessionContext& operator=(const SessionContext&& other) = delete;

    Privilege curr_privilege();

    std::optional<Isbn> curr_isbn();

    std::optional<UserId> curr_user_id();

    bool is_logged_in(const UserId& user_id);

    void select_book(const Isbn& isbn);

    void update_isbn(const Isbn& old_isbn, const Isbn& new_isbn);

    void require_privilige(const Privilege min_privilege);

    void push_session(const Session& session);

    void pop_session();

    ~SessionContext();
};
} // namespace bookstore
