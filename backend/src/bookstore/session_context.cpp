#include "bookstore/session_context.h"
#include "bookstore/types.h"
#include "error/error.h"
#include <optional>

namespace bookstore {

SessionContext::SessionContext() { session_context_.reserve(2000); }

Privilege SessionContext::curr_privilege() {
    if (session_context_.empty()) {
        return Privilege::GUEST;
    }
    return session_context_.back().privilege;
}

std::optional<Isbn> SessionContext::curr_isbn() {
    if (session_context_.empty()) {
        return std::nullopt;
    }
    std::optional<Isbn> ret = session_context_.back().isbn;
    return ret;
}

std::optional<UserId> SessionContext::curr_user_id() {
    if (session_context_.empty()) {
        return std::nullopt;
    }
    std::optional<UserId> ret = session_context_.back().user_id;
    return ret;
}

bool SessionContext::is_logged_in(const UserId& user_id) {
    for (auto it : session_context_) {
        if (it.user_id == user_id) {
            return true;
        }
    }
    return false;
}

void SessionContext::select_book(const Isbn& isbn) {
    if (session_context_.empty()) {
        throw BookStoreError("Empty account stack");
    }
    session_context_.back().isbn = isbn;
}

void SessionContext::update_isbn(const Isbn& old_isbn, const Isbn& new_isbn) {
    for (auto& it : session_context_) {
        if (it.isbn == old_isbn) {
            it.isbn = new_isbn;
        }
    }
}

void SessionContext::require_privilege(const Privilege min_privilege) {
    if (curr_privilege() < min_privilege) {
        throw BookStoreError("Privilege too low!");
    }
}

void SessionContext::log_in(const UserId& user_id, const Privilege privilege) {
    Session new_session{};
    new_session.user_id = user_id;
    new_session.privilege = privilege;
    if (session_context_.empty()) {
        new_session.isbn = std::nullopt;
        push_session(new_session);
        return;
    }
    new_session.isbn = std::nullopt;

    push_session(new_session);
}

void SessionContext::push_session(const Session& session) { session_context_.push_back(session); }

void SessionContext::pop_session() {
    if (session_context_.empty()) {
        throw BookStoreError("Empty session stack");
    }
    session_context_.pop_back();
}

std::vector<Session> SessionContext::session_state() const { return this->session_context_; }

SessionContext::~SessionContext() {}

} // namespace bookstore
