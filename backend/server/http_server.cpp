#include "http_server.h"

#include "bookstore/types.h"
#include "bookstore/validator.h"
#include "dto_json.h"
#include "error/error.h"

#include <chrono>
#include <cstdint>
#include <httplib.h>
#include <limits>
#include <nlohmann/json.hpp>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

// Guard against Windows <winnt.h> defining DELETE as a preprocessor macro.
#ifdef DELETE
#undef DELETE
#endif

namespace bookstore::server {

namespace {

using nlohmann::json;

struct ApiHttpError {
    int status;
    std::string_view code;
    std::string message;
};

void apply_cors_headers(httplib::Response& res) {
    // httplib::Headers is a multimap; guard each header so post-routing and error handlers never
    // emit duplicate Access-Control-* values (which Chromium rejects as CORS failures).
    if (!res.has_header("Access-Control-Allow-Origin")) {
        res.set_header("Access-Control-Allow-Origin", "*");
    }
    if (!res.has_header("Access-Control-Allow-Methods")) {
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, PATCH, DELETE, OPTIONS");
    }
    if (!res.has_header("Access-Control-Allow-Headers")) {
        res.set_header("Access-Control-Allow-Headers", "Content-Type");
    }
}

void write_json(httplib::Response& res, int status, const json& payload) {
    res.status = status;
    res.set_content(payload.dump(), "application/json; charset=utf-8");
}

void write_error(httplib::Response& res,
                 int status,
                 std::string_view code,
                 std::string_view message) {
    write_json(res, status, make_error_json(code, message));
}

bool parse_json_object(const httplib::Request& req, json& out, httplib::Response& res) {
    try {
        out = json::parse(req.body);
    } catch (const json::parse_error&) {
        write_error(res, 400, "INVALID_ARGUMENT", "Request body must be valid JSON");
        return false;
    }

    if (!out.is_object()) {
        write_error(res, 400, "INVALID_ARGUMENT", "Request body must be a JSON object");
        return false;
    }
    return true;
}

bool ensure_only_allowed_keys(const json& body,
                              const std::set<std::string_view>& allowed,
                              httplib::Response& res) {
    for (auto it = body.begin(); it != body.end(); ++it) {
        if (!allowed.contains(it.key())) {
            write_error(res, 400, "INVALID_ARGUMENT", "Unknown request field: " + it.key());
            return false;
        }
    }
    return true;
}

std::optional<std::string>
get_required_string(const json& body, const char* key, httplib::Response& res) {
    if (!body.contains(key) || !body[key].is_string()) {
        write_error(res,
                    400,
                    "INVALID_ARGUMENT",
                    std::string("Field '") + key + "' is required and must be a string");
        return std::nullopt;
    }
    return body[key].get<std::string>();
}

bool get_optional_string(const json& body,
                         const char* key,
                         std::optional<std::string>& out,
                         httplib::Response& res) {
    out.reset();
    if (!body.contains(key) || body[key].is_null()) {
        return true;
    }
    if (!body[key].is_string()) {
        write_error(
            res, 400, "INVALID_ARGUMENT", std::string("Field '") + key + "' must be a string");
        return false;
    }
    out = body[key].get<std::string>();
    return true;
}

std::optional<std::int32_t>
get_required_positive_int32(const json& body, const char* key, httplib::Response& res) {
    if (!body.contains(key) || body[key].is_boolean() || !body[key].is_number_integer()) {
        write_error(res,
                    400,
                    "INVALID_ARGUMENT",
                    std::string("Field '") + key + "' is required and must be an integer");
        return std::nullopt;
    }

    const auto raw = body[key].get<std::int64_t>();
    if (raw < 1 || raw > std::numeric_limits<std::int32_t>::max()) {
        write_error(res,
                    400,
                    "INVALID_ARGUMENT",
                    std::string("Field '") + key + "' must be between 1 and 2147483647");
        return std::nullopt;
    }

    try {
        return validator::parse_quantity(std::to_string(raw));
    } catch (const BookStoreError& err) {
        write_error(res, 400, "INVALID_ARGUMENT", err.message());
        return std::nullopt;
    }
}

ApiHttpError
map_bookstore_error(const BookStoreError& err, Privilege current_privilege, bool auth_endpoint) {
    const std::string& msg = err.message();

    if (msg.find("Empty session stack") != std::string::npos ||
        msg.find("Empty account stack") != std::string::npos ||
        msg.find("Invalid login state") != std::string::npos ||
        msg.find("Wrong password") != std::string::npos) {
        return {401, "UNAUTHENTICATED", msg};
    }

    if (msg.find("Privilege too low") != std::string::npos) {
        if (auth_endpoint || current_privilege == Privilege::GUEST) {
            return {401, "UNAUTHENTICATED", msg};
        }
        return {403, "FORBIDDEN", msg};
    }

    if (msg.find("doesn't exist") != std::string::npos) {
        return {404, "NOT_FOUND", msg};
    }

    if (msg.find("Insufficient stock") != std::string::npos) {
        return {409, "INSUFFICIENT_STOCK", msg};
    }

    if (msg.find("No book selected") != std::string::npos) {
        return {409, "NO_SELECTED_BOOK", msg};
    }

    if (msg.find("already exists") != std::string::npos ||
        msg.find("currently logged in") != std::string::npos) {
        return {409, "CONFLICT", msg};
    }

    if (msg.find("Invalid") != std::string::npos) {
        return {400, "INVALID_ARGUMENT", msg};
    }

    return {400, "INVALID_ARGUMENT", msg};
}

} // namespace

BookstoreHttpServer::BookstoreHttpServer(SessionContext& session_context,
                                         AccountManager& account_manager,
                                         BookManager& book_manager,
                                         LogManager& log_manager)
    : session_context_(session_context), account_manager_(account_manager),
      book_manager_(book_manager), log_manager_(log_manager),
      server_(std::make_unique<httplib::Server>()) {
    // Keep poll interval short and disable idle keep-alive accumulation so graceful shutdown
    // completes promptly on macOS, Windows, and Linux without lingering socket timeouts.
    server_->set_idle_interval(0, 50000);
    server_->set_keep_alive_max_count(1);
    register_routes();
}

BookstoreHttpServer::~BookstoreHttpServer() {
    stop();
    join_shutdown_thread();
}

int BookstoreHttpServer::bind(const std::string& host, int port) {
    if (port == 0) {
        bound_port_ = server_->bind_to_any_port(host);
        return bound_port_;
    }
    if (server_->bind_to_port(host, port)) {
        bound_port_ = port;
        return bound_port_;
    }
    bound_port_ = -1;
    return -1;
}

bool BookstoreHttpServer::listen_after_bind() {
    const bool ok = server_->listen_after_bind();
    join_shutdown_thread();
    return ok;
}

void BookstoreHttpServer::stop() {
    if (server_) {
        server_->stop();
    }
}

void BookstoreHttpServer::schedule_graceful_shutdown() {
    if (shutdown_scheduled_.exchange(true)) {
        return;
    }

    std::lock_guard<std::mutex> lock(shutdown_mutex_);
    shutdown_thread_ = std::thread([this]() {
        // Allow cpp-httplib to flush the HTTP 200 shutdown acknowledgement before closing sockets.
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        stop();
    });
}

void BookstoreHttpServer::join_shutdown_thread() {
    std::lock_guard<std::mutex> lock(shutdown_mutex_);
    if (shutdown_thread_.joinable()) {
        shutdown_thread_.join();
    }
}

void BookstoreHttpServer::register_routes() {
    server_->set_post_routing_handler(
        [](const httplib::Request& /*req*/, httplib::Response& res) { apply_cors_headers(res); });

    server_->set_error_handler([](const httplib::Request& /*req*/, httplib::Response& res) {
        apply_cors_headers(res);
        if (!res.body.empty()) {
            return;
        }
        if (res.status == 404) {
            write_error(res, 404, "NOT_FOUND", "Endpoint not found");
        } else if (res.status == 405) {
            write_error(res, 405, "INVALID_ARGUMENT", "HTTP method not allowed");
        }
    });

    server_->set_exception_handler(
        [](const httplib::Request& /*req*/, httplib::Response& res, std::exception_ptr ep) {
            apply_cors_headers(res);
            try {
                if (ep) {
                    std::rethrow_exception(ep);
                }
            } catch (const std::exception& ex) {
                write_error(res, 500, "INTERNAL_ERROR", ex.what());
                return;
            } catch (...) {
                write_error(res, 500, "INTERNAL_ERROR", "Unexpected server error");
                return;
            }
            write_error(res, 500, "INTERNAL_ERROR", "Unexpected server error");
        });

    server_->Options(R"(/api/v1/.*)", [](const httplib::Request& /*req*/, httplib::Response& res) {
        apply_cors_headers(res);
        res.status = 204;
    });

    auto handle_core_exception =
        [this](httplib::Response& res, const BookStoreError& err, bool auth_endpoint = false) {
            const auto mapped =
                map_bookstore_error(err, session_context_.curr_privilege(), auth_endpoint);
            write_error(res, mapped.status, mapped.code, mapped.message);
        };

    // ==================== System ====================

    server_->Get("/api/v1/system/health",
                 [](const httplib::Request& /*req*/, httplib::Response& res) {
                     write_json(res,
                                200,
                                json{
                                    {"status", "ok"},
                                    {"version", API_VERSION},
                                });
                 });

    server_->Post("/api/v1/system/shutdown",
                  [this](const httplib::Request& /*req*/, httplib::Response& res) {
                      res.set_header("Connection", "close");
                      write_json(res, 200, json{{"status", "shutting_down"}});
                      schedule_graceful_shutdown();
                  });

    // ==================== Session ====================

    server_->Get(
        "/api/v1/session", [this](const httplib::Request& /*req*/, httplib::Response& res) {
            std::lock_guard<std::mutex> lock(core_mutex_);
            write_json(res, 200, serialize_session_state(session_context_.session_state()));
        });

    server_->Post(
        "/api/v1/session/login",
        [this, handle_core_exception](const httplib::Request& req, httplib::Response& res) {
            json body;
            if (!parse_json_object(req, body, res) ||
                !ensure_only_allowed_keys(body, {"userId", "password"}, res)) {
                return;
            }

            const auto user_id = get_required_string(body, "userId", res);
            if (!user_id.has_value()) {
                return;
            }
            if (!validator::is_valid_user_id(*user_id)) {
                write_error(res, 400, "INVALID_ARGUMENT", "Invalid userId format");
                return;
            }

            std::optional<std::string> password_raw;
            if (!get_optional_string(body, "password", password_raw, res)) {
                return;
            }

            std::optional<Password> password;
            if (password_raw.has_value()) {
                if (!validator::is_valid_password(*password_raw)) {
                    write_error(res, 400, "INVALID_ARGUMENT", "Invalid password format");
                    return;
                }
                password.emplace(*password_raw);
            }

            std::lock_guard<std::mutex> lock(core_mutex_);
            try {
                account_manager_.su(UserId(*user_id), password);
                write_json(res, 200, serialize_session_state(session_context_.session_state()));
            } catch (const BookStoreError& err) {
                handle_core_exception(res, err, /*auth_endpoint=*/true);
            }
        });

    server_->Post(
        "/api/v1/session/logout",
        [this, handle_core_exception](const httplib::Request& /*req*/, httplib::Response& res) {
            std::lock_guard<std::mutex> lock(core_mutex_);
            try {
                account_manager_.logout();
                write_json(res, 200, serialize_session_state(session_context_.session_state()));
            } catch (const BookStoreError& err) {
                handle_core_exception(res, err, /*auth_endpoint=*/true);
            }
        });

    server_->Post(
        "/api/v1/session/selected-book",
        [this, handle_core_exception](const httplib::Request& req, httplib::Response& res) {
            json body;
            if (!parse_json_object(req, body, res) ||
                !ensure_only_allowed_keys(body, {"isbn"}, res)) {
                return;
            }

            const auto isbn_raw = get_required_string(body, "isbn", res);
            if (!isbn_raw.has_value()) {
                return;
            }
            if (!validator::is_valid_isbn(*isbn_raw)) {
                write_error(res, 400, "INVALID_ARGUMENT", "Invalid ISBN format");
                return;
            }

            std::lock_guard<std::mutex> lock(core_mutex_);
            try {
                const Isbn isbn(*isbn_raw);
                book_manager_.select_book(isbn);
                const auto books =
                    book_manager_.show_book(isbn, std::nullopt, std::nullopt, std::nullopt);
                if (books.empty()) {
                    write_error(res, 500, "INTERNAL_ERROR", "Selected book could not be reloaded");
                    return;
                }

                write_json(
                    res,
                    200,
                    json{
                        {"session", serialize_session_state(session_context_.session_state())},
                        {"book", serialize_book_info(books.front())},
                    });
            } catch (const BookStoreError& err) {
                handle_core_exception(res, err);
            }
        });

    // ==================== Accounts ====================

    server_->Post(
        "/api/v1/accounts/register",
        [this, handle_core_exception](const httplib::Request& req, httplib::Response& res) {
            json body;
            if (!parse_json_object(req, body, res) ||
                !ensure_only_allowed_keys(body, {"userId", "password", "username"}, res)) {
                return;
            }

            const auto user_id = get_required_string(body, "userId", res);
            const auto password = get_required_string(body, "password", res);
            const auto username = get_required_string(body, "username", res);
            if (!user_id.has_value() || !password.has_value() || !username.has_value()) {
                return;
            }

            if (!validator::is_valid_user_id(*user_id)) {
                write_error(res, 400, "INVALID_ARGUMENT", "Invalid userId format");
                return;
            }
            if (!validator::is_valid_password(*password)) {
                write_error(res, 400, "INVALID_ARGUMENT", "Invalid password format");
                return;
            }
            if (!validator::is_valid_username(*username)) {
                write_error(res, 400, "INVALID_ARGUMENT", "Invalid username format");
                return;
            }

            std::lock_guard<std::mutex> lock(core_mutex_);
            try {
                const AccountRecord created{
                    UserId(*user_id),
                    UserName(*username),
                    Password(*password),
                    Privilege::CUSTOMER,
                };
                account_manager_.register_account(
                    created.user_id, created.password, created.user_name);
                write_json(res, 201, serialize_account_summary(created, false));
            } catch (const BookStoreError& err) {
                handle_core_exception(res, err);
            }
        });

    server_->Get(
        "/api/v1/accounts",
        [this, handle_core_exception](const httplib::Request& /*req*/, httplib::Response& res) {
            std::lock_guard<std::mutex> lock(core_mutex_);
            try {
                const auto accounts = account_manager_.list_accounts();
                json items = json::array();
                for (const auto& record : accounts) {
                    const bool online = session_context_.is_logged_in(record.user_id);
                    items.push_back(serialize_account_summary(record, online));
                }

                write_json(res,
                           200,
                           json{
                               {"total", accounts.size()},
                               {"accounts", std::move(items)},
                           });
            } catch (const BookStoreError& err) {
                handle_core_exception(res, err);
            }
        });

    server_->Post(
        "/api/v1/accounts",
        [this, handle_core_exception](const httplib::Request& req, httplib::Response& res) {
            json body;
            if (!parse_json_object(req, body, res) ||
                !ensure_only_allowed_keys(
                    body, {"userId", "password", "privilege", "username"}, res)) {
                return;
            }

            const auto user_id = get_required_string(body, "userId", res);
            const auto password = get_required_string(body, "password", res);
            const auto username = get_required_string(body, "username", res);
            if (!user_id.has_value() || !password.has_value() || !username.has_value()) {
                return;
            }

            if (!body.contains("privilege") || body["privilege"].is_boolean() ||
                !body["privilege"].is_number_integer()) {
                write_error(res,
                            400,
                            "INVALID_ARGUMENT",
                            "Field 'privilege' is required and must be 1 or 3");
                return;
            }

            const auto priv_raw = body["privilege"].get<std::int64_t>();
            if (priv_raw != 1 && priv_raw != 3) {
                write_error(res,
                            400,
                            "INVALID_ARGUMENT",
                            "Field 'privilege' must be 1 (CUSTOMER) or 3 (EMPLOYEE)");
                return;
            }

            if (!validator::is_valid_user_id(*user_id)) {
                write_error(res, 400, "INVALID_ARGUMENT", "Invalid userId format");
                return;
            }
            if (!validator::is_valid_password(*password)) {
                write_error(res, 400, "INVALID_ARGUMENT", "Invalid password format");
                return;
            }
            if (!validator::is_valid_username(*username)) {
                write_error(res, 400, "INVALID_ARGUMENT", "Invalid username format");
                return;
            }

            const auto privilege = priv_raw == 1 ? Privilege::CUSTOMER : Privilege::EMPLOYEE;

            std::lock_guard<std::mutex> lock(core_mutex_);
            try {
                const AccountRecord created{
                    UserId(*user_id),
                    UserName(*username),
                    Password(*password),
                    privilege,
                };
                account_manager_.user_add(
                    created.user_id, created.password, created.privilege, created.user_name);
                write_json(res, 201, serialize_account_summary(created, false));
            } catch (const BookStoreError& err) {
                handle_core_exception(res, err);
            }
        });

    server_->Put(
        R"(/api/v1/accounts/([^/]+)/password)",
        [this, handle_core_exception](const httplib::Request& req, httplib::Response& res) {
            const std::string user_id = req.matches[1];
            if (!validator::is_valid_user_id(user_id)) {
                write_error(res, 400, "INVALID_ARGUMENT", "Invalid userId path parameter");
                return;
            }

            json body;
            if (!parse_json_object(req, body, res) ||
                !ensure_only_allowed_keys(body, {"currentPassword", "newPassword"}, res)) {
                return;
            }

            const auto new_password_raw = get_required_string(body, "newPassword", res);
            if (!new_password_raw.has_value()) {
                return;
            }
            if (!validator::is_valid_password(*new_password_raw)) {
                write_error(res, 400, "INVALID_ARGUMENT", "Invalid newPassword format");
                return;
            }

            std::optional<std::string> curr_password_raw;
            if (!get_optional_string(body, "currentPassword", curr_password_raw, res)) {
                return;
            }

            std::optional<Password> curr_password;
            if (curr_password_raw.has_value()) {
                if (!validator::is_valid_password(*curr_password_raw)) {
                    write_error(res, 400, "INVALID_ARGUMENT", "Invalid currentPassword format");
                    return;
                }
                curr_password.emplace(*curr_password_raw);
            }

            std::lock_guard<std::mutex> lock(core_mutex_);
            try {
                account_manager_.change_password(
                    UserId(user_id), Password(*new_password_raw), curr_password);
                res.status = 204;
            } catch (const BookStoreError& err) {
                handle_core_exception(res, err, /*auth_endpoint=*/true);
            }
        });

    server_->Delete(
        R"(/api/v1/accounts/([^/]+))",
        [this, handle_core_exception](const httplib::Request& req, httplib::Response& res) {
            const std::string user_id = req.matches[1];
            if (!validator::is_valid_user_id(user_id)) {
                write_error(res, 400, "INVALID_ARGUMENT", "Invalid userId path parameter");
                return;
            }

            std::lock_guard<std::mutex> lock(core_mutex_);
            try {
                account_manager_.delete_account(UserId(user_id));
                res.status = 204;
            } catch (const BookStoreError& err) {
                handle_core_exception(res, err);
            }
        });

    // ==================== Books ====================

    server_->Get(
        "/api/v1/books",
        [this, handle_core_exception](const httplib::Request& req, httplib::Response& res) {
            if (req.params.size() > 1) {
                write_error(res,
                            400,
                            "INVALID_ARGUMENT",
                            "At most one filter parameter (isbn, name, author, keyword) "
                            "may be specified");
                return;
            }

            std::optional<Isbn> isbn;
            std::optional<BookName> name;
            std::optional<Author> author;
            std::optional<Keyword> keyword;

            if (req.params.size() == 1) {
                const auto& [param_key, param_val] = *req.params.begin();
                if (param_key == "isbn") {
                    if (!validator::is_valid_isbn(param_val)) {
                        write_error(res, 400, "INVALID_ARGUMENT", "Invalid isbn filter");
                        return;
                    }
                    isbn.emplace(param_val);
                } else if (param_key == "name") {
                    if (!validator::is_valid_book_name(param_val)) {
                        write_error(res, 400, "INVALID_ARGUMENT", "Invalid name filter");
                        return;
                    }
                    name.emplace(param_val);
                } else if (param_key == "author") {
                    if (!validator::is_valid_author(param_val)) {
                        write_error(res, 400, "INVALID_ARGUMENT", "Invalid author filter");
                        return;
                    }
                    author.emplace(param_val);
                } else if (param_key == "keyword") {
                    if (!validator::is_valid_keyword(param_val)) {
                        write_error(res, 400, "INVALID_ARGUMENT", "Invalid keyword filter");
                        return;
                    }
                    keyword.emplace(param_val);
                } else {
                    write_error(
                        res, 400, "INVALID_ARGUMENT", "Unknown query parameter: " + param_key);
                    return;
                }
            }

            std::lock_guard<std::mutex> lock(core_mutex_);
            try {
                const auto books = book_manager_.show_book(isbn, name, author, keyword);
                json items = json::array();
                for (const auto& book : books) {
                    items.push_back(serialize_book_info(book));
                }

                write_json(res,
                           200,
                           json{
                               {"total", books.size()},
                               {"books", std::move(items)},
                           });
            } catch (const BookStoreError& err) {
                handle_core_exception(res, err);
            }
        });

    server_->Post(
        "/api/v1/books/buy",
        [this, handle_core_exception](const httplib::Request& req, httplib::Response& res) {
            json body;
            if (!parse_json_object(req, body, res) ||
                !ensure_only_allowed_keys(body, {"isbn", "quantity"}, res)) {
                return;
            }

            const auto isbn_raw = get_required_string(body, "isbn", res);
            const auto quantity = get_required_positive_int32(body, "quantity", res);
            if (!isbn_raw.has_value() || !quantity.has_value()) {
                return;
            }
            if (!validator::is_valid_isbn(*isbn_raw)) {
                write_error(res, 400, "INVALID_ARGUMENT", "Invalid ISBN format");
                return;
            }

            std::lock_guard<std::mutex> lock(core_mutex_);
            try {
                const Money total_cents =
                    book_manager_.buy_book(Isbn(*isbn_raw), static_cast<std::uint64_t>(*quantity));
                write_json(res,
                           200,
                           json{
                               {"isbn", *isbn_raw},
                               {"quantity", *quantity},
                               {"totalCostCents", total_cents},
                               {"totalCost", format_money(total_cents)},
                           });
            } catch (const BookStoreError& err) {
                handle_core_exception(res, err);
            }
        });

    server_->Patch(
        "/api/v1/books/selected",
        [this, handle_core_exception](const httplib::Request& req, httplib::Response& res) {
            json body;
            if (!parse_json_object(req, body, res) ||
                !ensure_only_allowed_keys(
                    body, {"isbn", "name", "author", "keywords", "price"}, res)) {
                return;
            }

            if (body.empty()) {
                write_error(res,
                            400,
                            "INVALID_ARGUMENT",
                            "At least one field must be provided for modification");
                return;
            }

            std::optional<Isbn> isbn;
            std::optional<BookName> name;
            std::optional<Author> author;
            std::optional<Keywords> keywords;
            std::optional<Money> price;

            if (body.contains("isbn")) {
                if (!body["isbn"].is_string() ||
                    !validator::is_valid_isbn(body["isbn"].get<std::string>())) {
                    write_error(res, 400, "INVALID_ARGUMENT", "Invalid isbn value");
                    return;
                }
                isbn.emplace(body["isbn"].get<std::string>());
            }

            if (body.contains("name")) {
                if (!body["name"].is_string() ||
                    !validator::is_valid_book_name(body["name"].get<std::string>())) {
                    write_error(res, 400, "INVALID_ARGUMENT", "Invalid name value");
                    return;
                }
                name.emplace(body["name"].get<std::string>());
            }

            if (body.contains("author")) {
                if (!body["author"].is_string() ||
                    !validator::is_valid_author(body["author"].get<std::string>())) {
                    write_error(res, 400, "INVALID_ARGUMENT", "Invalid author value");
                    return;
                }
                author.emplace(body["author"].get<std::string>());
            }

            if (body.contains("keywords")) {
                if (!body["keywords"].is_string() ||
                    !validator::is_valid_keywords(body["keywords"].get<std::string>())) {
                    write_error(res, 400, "INVALID_ARGUMENT", "Invalid keywords value");
                    return;
                }
                keywords.emplace(body["keywords"].get<std::string>());
            }

            if (body.contains("price")) {
                if (!body["price"].is_string()) {
                    write_error(
                        res, 400, "INVALID_ARGUMENT", "Field 'price' must be a decimal string");
                    return;
                }
                try {
                    price = validator::parse_price(body["price"].get<std::string>());
                } catch (const BookStoreError& err) {
                    write_error(res, 400, "INVALID_ARGUMENT", err.message());
                    return;
                }
            }

            std::lock_guard<std::mutex> lock(core_mutex_);
            try {
                book_manager_.modify(isbn, name, author, keywords, price);
                const auto current_isbn = session_context_.curr_isbn();
                if (!current_isbn.has_value()) {
                    write_error(
                        res, 500, "INTERNAL_ERROR", "Selected book lost after modification");
                    return;
                }
                const auto books =
                    book_manager_.show_book(current_isbn, std::nullopt, std::nullopt, std::nullopt);
                if (books.empty()) {
                    write_error(res, 500, "INTERNAL_ERROR", "Modified book could not be reloaded");
                    return;
                }
                write_json(res, 200, serialize_book_info(books.front()));
            } catch (const BookStoreError& err) {
                handle_core_exception(res, err);
            }
        });

    server_->Post(
        "/api/v1/books/selected/import",
        [this, handle_core_exception](const httplib::Request& req, httplib::Response& res) {
            json body;
            if (!parse_json_object(req, body, res) ||
                !ensure_only_allowed_keys(body, {"quantity", "totalCost"}, res)) {
                return;
            }

            const auto quantity = get_required_positive_int32(body, "quantity", res);
            const auto total_cost_raw = get_required_string(body, "totalCost", res);
            if (!quantity.has_value() || !total_cost_raw.has_value()) {
                return;
            }

            Money total_cost_cents = 0;
            try {
                total_cost_cents = validator::parse_total_cost(*total_cost_raw);
            } catch (const BookStoreError& err) {
                write_error(res, 400, "INVALID_ARGUMENT", err.message());
                return;
            }

            std::lock_guard<std::mutex> lock(core_mutex_);
            try {
                book_manager_.import(static_cast<std::uint64_t>(*quantity), total_cost_cents);
                const auto current_isbn = session_context_.curr_isbn();
                if (!current_isbn.has_value()) {
                    write_error(res, 500, "INTERNAL_ERROR", "Selected book lost after import");
                    return;
                }
                const auto books =
                    book_manager_.show_book(current_isbn, std::nullopt, std::nullopt, std::nullopt);
                if (books.empty()) {
                    write_error(res, 500, "INTERNAL_ERROR", "Imported book could not be reloaded");
                    return;
                }
                write_json(res, 200, serialize_book_info(books.front()));
            } catch (const BookStoreError& err) {
                handle_core_exception(res, err);
            }
        });

    // ==================== Finance ====================

    server_->Get(
        "/api/v1/finance/summary",
        [this, handle_core_exception](const httplib::Request& req, httplib::Response& res) {
            if (req.params.size() > 1) {
                write_error(res,
                            400,
                            "INVALID_ARGUMENT",
                            "Only optional query parameter 'count' is allowed");
                return;
            }

            std::optional<std::int32_t> parsed_count;
            if (req.params.size() == 1) {
                const auto& [param_key, param_val] = *req.params.begin();
                if (param_key != "count") {
                    write_error(
                        res, 400, "INVALID_ARGUMENT", "Unknown query parameter: " + param_key);
                    return;
                }
                try {
                    parsed_count = validator::parse_count(param_val);
                } catch (const BookStoreError& err) {
                    write_error(res, 400, "INVALID_ARGUMENT", err.message());
                    return;
                }
            }

            std::optional<std::size_t> count_arg;
            if (parsed_count.has_value()) {
                count_arg = static_cast<std::size_t>(*parsed_count);
            }

            std::lock_guard<std::mutex> lock(core_mutex_);
            try {
                const auto totals = log_manager_.show_finance(count_arg);
                write_json(res, 200, serialize_finance_summary(parsed_count, totals));
            } catch (const BookStoreError& err) {
                handle_core_exception(res, err);
            }
        });

    server_->Get(
        "/api/v1/finance/report",
        [this, handle_core_exception](const httplib::Request& /*req*/, httplib::Response& res) {
            std::lock_guard<std::mutex> lock(core_mutex_);
            try {
                const auto report = log_manager_.report_finance();
                write_json(res, 200, serialize_finance_report(report));
            } catch (const BookStoreError& err) {
                handle_core_exception(res, err);
            }
        });

    // ==================== Audit & Reports ====================

    server_->Get(
        "/api/v1/reports/employees",
        [this, handle_core_exception](const httplib::Request& /*req*/, httplib::Response& res) {
            std::lock_guard<std::mutex> lock(core_mutex_);
            try {
                const auto report = log_manager_.report_employee();
                write_json(res, 200, serialize_employee_report(report));
            } catch (const BookStoreError& err) {
                handle_core_exception(res, err);
            }
        });

    server_->Get(
        "/api/v1/logs/system",
        [this, handle_core_exception](const httplib::Request& /*req*/, httplib::Response& res) {
            std::lock_guard<std::mutex> lock(core_mutex_);
            try {
                const auto sys_log = log_manager_.show_log();
                write_json(res, 200, serialize_system_log(sys_log));
            } catch (const BookStoreError& err) {
                handle_core_exception(res, err);
            }
        });
}

} // namespace bookstore::server
