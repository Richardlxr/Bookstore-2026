#pragma once

#include "bookstore/types.h"
#include <optional>
#include <vector>

namespace bookstore {

/**
 * @brief Runtime login session stack and privilege/book-selection context
 *
 * Maintains the LIFO stack of active login sessions in memory, providing
 * current privilege lookup, online-status checks, and per-session selected
 * book tracking across nested logins.
 */
class SessionContext {
private:
    std::vector<Session> session_context_;

public:
    /**
     * @brief Construct an empty SessionContext with no active login sessions
     */
    explicit SessionContext();

    SessionContext(const SessionContext& other) = delete;

    SessionContext& operator=(const SessionContext& other) = delete;

    SessionContext(const SessionContext&& other) = delete;

    SessionContext& operator=(const SessionContext&& other) = delete;

    /**
     * @brief Get the effective privilege level of the current session
     *
     * @return Privilege of the top session, or Privilege::GUEST if no account is logged in
     */
    Privilege curr_privilege();

    /**
     * @brief Get the ISBN of the book selected in the current session
     *
     * @return Selected book ISBN, or std::nullopt if no account is logged in or no book is selected
     */
    std::optional<Isbn> curr_isbn();

    /**
     * @brief Get the user ID of the currently logged-in account
     *
     * @return User ID of the top session, or std::nullopt if no account is logged in
     */
    std::optional<UserId> curr_user_id();

    /**
     * @brief Check whether a given account is currently present anywhere in the login stack
     *
     * @param user_id User ID to check
     * @return true if the account is logged in on at least one stack frame, false otherwise
     */
    bool is_logged_in(const UserId& user_id);

    /**
     * @brief Set the selected book ISBN for the current top session
     *
     * @param isbn ISBN of the book to select
     */
    void select_book(const Isbn& isbn);

    /**
     * @brief Synchronize selected book ISBN across all stack frames after a book ISBN change
     *
     * @param old_isbn Original ISBN before modification
     * @param new_isbn New ISBN to replace matching selections
     */
    void update_isbn(const Isbn& old_isbn, const Isbn& new_isbn);

    /**
     * @brief Verify that the current effective privilege meets or exceeds the required minimum
     *
     * @param min_privilege Minimum privilege level required for the operation
     * @throws bookstore::BookStoreError if current privilege is lower than min_privilege
     */
    void require_privilege(const Privilege min_privilege);

    /**
     * @brief Push a new login session for the given account with no book initially selected
     *
     * @param user_id User ID of the authenticated account
     * @param privilege Privilege level of the authenticated account
     */
    void log_in(const UserId& user_id, const Privilege privilege);

    /**
     * @brief Push a new login session onto the top of the session stack
     *
     * @param session Session record to push
     */
    void push_session(const Session& session);

    /**
     * @brief Pop the most recently pushed session from the login stack
     *
     * @throws bookstore::BookStoreError if the session stack is empty
     */
    void pop_session();

    /**
     * @brief Return a snapshot of the current login session stack ordered from bottom to top
     *
     * @return Vector of active Session frames (empty when no account is logged in)
     */
    std::vector<Session> session_state() const;

    /**
     * @brief Destroy the SessionContext
     */
    ~SessionContext();
};
} // namespace bookstore
