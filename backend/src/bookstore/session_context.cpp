#include "bookstore/session_context.h"

namespace bookstore {

SessionContext::SessionContext() {}

Privilege SessionContext::curr_privilege() {}

std::optional<Isbn> SessionContext::curr_isbn() {}

std::optional<UserId> SessionContext::curr_user_id() {}

bool SessionContext::is_logged_in(const UserId& user_id) {}

void SessionContext::select_book(const Isbn& isbn) {}

void SessionContext::update_isbn(const Isbn& old_isbn, const Isbn& new_isbn) {}

void SessionContext::require_privilige(const Privilege min_privilege) {}

void SessionContext::push_session(const Session& session) {}

void SessionContext::pop_session() {}

SessionContext::~SessionContext() {}

} // namespace bookstore
