#pragma once

#include "bookstore/account_manager.h"
#include "bookstore/book_manager.h"
#include "bookstore/log_manager.h"
#include "bookstore/session_context.h"
#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace httplib {
class Server;
} // namespace httplib

namespace bookstore::server {

/**
 * @brief Local HTTP/JSON adapter exposing bookstore_core over the OpenAPI 3.0.3 contract
 *
 * Mirrors the role of bookstore::Parser for GUI clients: validates incoming payloads
 * via bookstore::validator, serializes requests with a single mutex against the shared
 * single-desktop SessionContext, delegates domain operations to the core managers, and
 * maps BookStoreError exceptions to structured HTTP error responses.
 */
class BookstoreHttpServer {
public:
    /**
     * @brief Construct an HTTP server bound to existing core bookstore domain managers
     *
     * @param session_context Reference to the active login session stack
     * @param account_manager Reference to the account domain manager
     * @param book_manager Reference to the book domain manager
     * @param log_manager Reference to the log and finance domain manager
     */
    BookstoreHttpServer(SessionContext& session_context,
                        AccountManager& account_manager,
                        BookManager& book_manager,
                        LogManager& log_manager);

    BookstoreHttpServer(const BookstoreHttpServer&) = delete;
    BookstoreHttpServer& operator=(const BookstoreHttpServer&) = delete;
    BookstoreHttpServer(BookstoreHttpServer&&) = delete;
    BookstoreHttpServer& operator=(BookstoreHttpServer&&) = delete;

    /**
     * @brief Stop the HTTP server if running and join any graceful shutdown thread
     */
    ~BookstoreHttpServer();

    /**
     * @brief Bind the listening socket to a host and port
     *
     * @param host Bind address (recommended: "127.0.0.1")
     * @param port Listening TCP port, or 0 to let the OS assign an available ephemeral port
     * @return Bound port (> 0) on success, or -1 if binding failed
     */
    int bind(const std::string& host, int port);

    /**
     * @brief Enter the blocking HTTP request loop after a successful bind()
     *
     * @return true if the server exited cleanly after listening, false on listen error
     */
    bool listen_after_bind();

    /**
     * @brief Request the HTTP listening loop to stop cleanly (thread-safe, idempotent)
     */
    void stop();

    /**
     * @brief Return the actual port bound by the last successful bind() call
     *
     * @return Bound TCP port, or -1 if not bound
     */
    [[nodiscard]] int bound_port() const noexcept { return bound_port_; }

private:
    void register_routes();
    void schedule_graceful_shutdown();
    void join_shutdown_thread();

    SessionContext& session_context_;
    AccountManager& account_manager_;
    BookManager& book_manager_;
    LogManager& log_manager_;

    std::unique_ptr<httplib::Server> server_;
    std::mutex core_mutex_;

    std::mutex shutdown_mutex_;
    std::atomic<bool> shutdown_scheduled_{false};
    std::thread shutdown_thread_;
    int bound_port_{-1};
};

} // namespace bookstore::server
