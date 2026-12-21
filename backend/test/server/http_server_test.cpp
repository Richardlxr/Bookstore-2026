#include "bookstore/account_manager.h"
#include "bookstore/book_manager.h"
#include "bookstore/log_manager.h"
#include "bookstore/session_context.h"
#include "http_server.h"

#include <chrono>
#include <filesystem>
#include <gtest/gtest.h>
#include <httplib.h>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>
#include <thread>

#ifdef DELETE
#undef DELETE
#endif

namespace fs = std::filesystem;

using bookstore::AccountManager;
using bookstore::BookManager;
using bookstore::LogManager;
using bookstore::SessionContext;
using bookstore::server::BookstoreHttpServer;
using nlohmann::json;

/**
 * @brief Integration test fixture exercising BookstoreHttpServer over real localhost TCP/HTTP
 *
 * Each test runs against an isolated temporary directory and an OS-assigned ephemeral port
 * (`--port 0`). restart_server() stops the running server, destroys all core managers (flushing
 * disk buffers), and spins up a fresh server against the same data directory to verify
 * persistence across restarts.
 */
class HttpServerContractTest : public ::testing::Test {
protected:
    fs::path test_dir_;
    fs::path data_dir_;

    std::unique_ptr<SessionContext> session_context_;
    std::unique_ptr<LogManager> log_manager_;
    std::unique_ptr<AccountManager> account_manager_;
    std::unique_ptr<BookManager> book_manager_;
    std::unique_ptr<BookstoreHttpServer> server_;
    std::thread server_thread_;
    int port_{-1};

    void start_server() {
        const std::string account_path = (data_dir_ / "account").string();
        const std::string book_path = (data_dir_ / "book").string();
        const std::string log_path = (data_dir_ / "log").string();

        session_context_ = std::make_unique<SessionContext>();
        log_manager_ = std::make_unique<LogManager>(log_path, *session_context_);
        account_manager_ =
            std::make_unique<AccountManager>(account_path, *session_context_, *log_manager_);
        book_manager_ = std::make_unique<BookManager>(book_path, *session_context_, *log_manager_);
        server_ = std::make_unique<BookstoreHttpServer>(
            *session_context_, *account_manager_, *book_manager_, *log_manager_);

        port_ = server_->bind("127.0.0.1", 0);
        ASSERT_GT(port_, 0);

        server_thread_ = std::thread([this]() { server_->listen_after_bind(); });

        // Poll health endpoint until the listener loop is accepting connections.
        httplib::Client probe("127.0.0.1", port_);
        bool ready = false;
        for (int attempt = 0; attempt < 50; ++attempt) {
            if (auto res = probe.Get("/api/v1/system/health"); res && res->status == 200) {
                ready = true;
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        ASSERT_TRUE(ready) << "BookstoreHttpServer failed to become ready";
    }

    void stop_server() {
        if (server_) {
            server_->stop();
        }
        if (server_thread_.joinable()) {
            server_thread_.join();
        }
        server_.reset();
        book_manager_.reset();
        account_manager_.reset();
        log_manager_.reset();
        session_context_.reset();
        port_ = -1;
    }

    void restart_server() {
        stop_server();
        start_server();
    }

    httplib::Client make_client() const {
        httplib::Client client("127.0.0.1", port_);
        client.set_connection_timeout(5, 0);
        client.set_read_timeout(5, 0);
        return client;
    }

    static json parse_body(const httplib::Result& res) {
        EXPECT_TRUE(res != nullptr);
        if (!res) {
            return json{};
        }
        return json::parse(res->body);
    }

    void SetUp() override {
        const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
        const std::string test_name = info != nullptr ? info->name() : "default";

        test_dir_ = fs::temp_directory_path() / "bookstore_http_server_test" / test_name;
        data_dir_ = test_dir_ / "data";

        fs::remove_all(test_dir_);
        fs::create_directories(data_dir_);

        start_server();
    }

    void TearDown() override {
        stop_server();
        fs::remove_all(test_dir_);
    }
};

// ==================== System, CORS, and Error Envelope ====================

TEST_F(HttpServerContractTest, HealthCorsAndErrorEnvelope) {
    auto client = make_client();

    // Health endpoint
    auto health = client.Get("/api/v1/system/health");
    ASSERT_TRUE(health);
    EXPECT_EQ(health->status, 200);
    EXPECT_EQ(health->get_header_value_count("Access-Control-Allow-Origin"), 1U);
    EXPECT_EQ(health->get_header_value("Access-Control-Allow-Origin"), "*");
    const auto health_json = parse_body(health);
    EXPECT_EQ(health_json["status"], "ok");
    EXPECT_EQ(health_json["version"], "1.0.0");

    // CORS preflight (verify headers are not duplicated across route + post-routing handlers)
    auto preflight = client.Options("/api/v1/books");
    ASSERT_TRUE(preflight);
    EXPECT_EQ(preflight->status, 204);
    EXPECT_EQ(preflight->get_header_value_count("Access-Control-Allow-Origin"), 1U);
    EXPECT_EQ(preflight->get_header_value_count("Access-Control-Allow-Methods"), 1U);
    EXPECT_EQ(preflight->get_header_value_count("Access-Control-Allow-Headers"), 1U);
    EXPECT_EQ(preflight->get_header_value("Access-Control-Allow-Origin"), "*");
    EXPECT_NE(preflight->get_header_value("Access-Control-Allow-Methods").find("PATCH"),
              std::string::npos);

    // Unknown route returns standard ErrorResponse envelope with a single CORS origin header
    auto missing = client.Get("/api/v1/nonexistent");
    ASSERT_TRUE(missing);
    EXPECT_EQ(missing->status, 404);
    EXPECT_EQ(missing->get_header_value_count("Access-Control-Allow-Origin"), 1U);
    const auto missing_json = parse_body(missing);
    EXPECT_EQ(missing_json["error"]["code"], "NOT_FOUND");

    // Malformed JSON returns 400 INVALID_ARGUMENT without duplicating CORS headers
    auto malformed = client.Post("/api/v1/session/login", "{not-json", "application/json");
    ASSERT_TRUE(malformed);
    EXPECT_EQ(malformed->status, 400);
    EXPECT_EQ(malformed->get_header_value_count("Access-Control-Allow-Origin"), 1U);
    EXPECT_EQ(parse_body(malformed)["error"]["code"], "INVALID_ARGUMENT");
}

// ==================== Session Stack & Accounts Contract ====================

TEST_F(HttpServerContractTest, SessionStackPrivilegeAndPasswordStripping) {
    auto client = make_client();

    // Initial guest state
    auto init_session = client.Get("/api/v1/session");
    ASSERT_TRUE(init_session);
    EXPECT_EQ(init_session->status, 200);
    const auto init_json = parse_body(init_session);
    EXPECT_FALSE(init_json["isAuthenticated"].get<bool>());
    EXPECT_TRUE(init_json["currentUserId"].is_null());
    EXPECT_EQ(init_json["currentPrivilege"], 0);
    EXPECT_EQ(init_json["depth"], 0);
    EXPECT_TRUE(init_json["stack"].empty());

    // Guest is rejected from protected endpoints with 401
    auto guest_books = client.Get("/api/v1/books");
    ASSERT_TRUE(guest_books);
    EXPECT_EQ(guest_books->status, 401);
    EXPECT_EQ(parse_body(guest_books)["error"]["code"], "UNAUTHENTICATED");

    auto guest_accounts = client.Get("/api/v1/accounts");
    ASSERT_TRUE(guest_accounts);
    EXPECT_EQ(guest_accounts->status, 401);

    auto guest_logout = client.Post("/api/v1/session/logout", "", "application/json");
    ASSERT_TRUE(guest_logout);
    EXPECT_EQ(guest_logout->status, 401);

    // Guest self-registration (201, no password returned)
    auto reg =
        client.Post("/api/v1/accounts/register",
                    json{{"userId", "alice"}, {"password", "pass1"}, {"username", "Alice"}}.dump(),
                    "application/json");
    ASSERT_TRUE(reg);
    EXPECT_EQ(reg->status, 201);
    const auto reg_json = parse_body(reg);
    EXPECT_EQ(reg_json["userId"], "alice");
    EXPECT_EQ(reg_json["username"], "Alice");
    EXPECT_EQ(reg_json["privilege"], 1);
    EXPECT_FALSE(reg_json["isLoggedIn"].get<bool>());
    EXPECT_FALSE(reg_json.contains("password"));

    // Duplicate registration returns 409
    auto dup_reg =
        client.Post("/api/v1/accounts/register",
                    json{{"userId", "alice"}, {"password", "pass2"}, {"username", "Alice2"}}.dump(),
                    "application/json");
    ASSERT_TRUE(dup_reg);
    EXPECT_EQ(dup_reg->status, 409);

    // Wrong password & unknown account login
    auto wrong_pw = client.Post("/api/v1/session/login",
                                json{{"userId", "root"}, {"password", "bad"}}.dump(),
                                "application/json");
    ASSERT_TRUE(wrong_pw);
    EXPECT_EQ(wrong_pw->status, 401);

    auto unknown_user = client.Post("/api/v1/session/login",
                                    json{{"userId", "ghost"}, {"password", "pw"}}.dump(),
                                    "application/json");
    ASSERT_TRUE(unknown_user);
    EXPECT_EQ(unknown_user->status, 404);

    // Admin login
    auto root_login = client.Post("/api/v1/session/login",
                                  json{{"userId", "root"}, {"password", "sjtu"}}.dump(),
                                  "application/json");
    ASSERT_TRUE(root_login);
    EXPECT_EQ(root_login->status, 200);
    EXPECT_EQ(parse_body(root_login)["currentPrivilege"], 7);

    // Create employee via POST /api/v1/accounts
    auto add_emp = client.Post(
        "/api/v1/accounts",
        json{{"userId", "emp1"}, {"password", "epw"}, {"privilege", 3}, {"username", "Emp"}}.dump(),
        "application/json");
    ASSERT_TRUE(add_emp);
    EXPECT_EQ(add_emp->status, 201);
    EXPECT_FALSE(parse_body(add_emp).contains("password"));

    // Invalid creatable privilege (7) rejected with 400
    auto bad_priv = client.Post(
        "/api/v1/accounts",
        json{{"userId", "adm2"}, {"password", "pw"}, {"privilege", 7}, {"username", "A"}}.dump(),
        "application/json");
    ASSERT_TRUE(bad_priv);
    EXPECT_EQ(bad_priv->status, 400);

    // Nested passwordless login to alice
    auto nested_alice =
        client.Post("/api/v1/session/login", json{{"userId", "alice"}}.dump(), "application/json");
    ASSERT_TRUE(nested_alice);
    EXPECT_EQ(nested_alice->status, 200);
    const auto nested_json = parse_body(nested_alice);
    EXPECT_EQ(nested_json["depth"], 2);
    EXPECT_EQ(nested_json["currentUserId"], "alice");
    EXPECT_EQ(nested_json["stack"][0]["userId"], "root");
    EXPECT_EQ(nested_json["stack"][1]["userId"], "alice");

    // Customer receives 403 FORBIDDEN on admin/employee routes
    auto cust_accounts = client.Get("/api/v1/accounts");
    ASSERT_TRUE(cust_accounts);
    EXPECT_EQ(cust_accounts->status, 403);
    EXPECT_EQ(parse_body(cust_accounts)["error"]["code"], "FORBIDDEN");

    // Customer cannot omit currentPassword when changing password (401)
    auto cust_passwd_omit = client.Put("/api/v1/accounts/alice/password",
                                       json{{"newPassword", "pass2"}}.dump(),
                                       "application/json");
    ASSERT_TRUE(cust_passwd_omit);
    EXPECT_EQ(cust_passwd_omit->status, 401);

    // Logout alice back to root
    auto pop_alice = client.Post("/api/v1/session/logout", "", "application/json");
    ASSERT_TRUE(pop_alice);
    EXPECT_EQ(pop_alice->status, 200);
    EXPECT_EQ(parse_body(pop_alice)["currentUserId"], "root");

    // Admin lists accounts: sorted by userId, isLoggedIn accurate, strictly no password field
    auto list_res = client.Get("/api/v1/accounts");
    ASSERT_TRUE(list_res);
    EXPECT_EQ(list_res->status, 200);
    const auto list_json = parse_body(list_res);
    ASSERT_EQ(list_json["total"], 3);
    EXPECT_EQ(list_json["accounts"][0]["userId"], "alice");
    EXPECT_FALSE(list_json["accounts"][0]["isLoggedIn"].get<bool>());
    EXPECT_EQ(list_json["accounts"][1]["userId"], "emp1");
    EXPECT_FALSE(list_json["accounts"][1]["isLoggedIn"].get<bool>());
    EXPECT_EQ(list_json["accounts"][2]["userId"], "root");
    EXPECT_TRUE(list_json["accounts"][2]["isLoggedIn"].get<bool>());
    for (const auto& acc : list_json["accounts"]) {
        EXPECT_FALSE(acc.contains("password"));
    }

    // Admin can reset alice's password without currentPassword
    auto admin_passwd = client.Put("/api/v1/accounts/alice/password",
                                   json{{"newPassword", "pass_reset"}}.dump(),
                                   "application/json");
    ASSERT_TRUE(admin_passwd);
    EXPECT_EQ(admin_passwd->status, 204);

    // Deleting logged-in root returns 409; deleting offline emp1 returns 204
    auto del_online = client.Delete("/api/v1/accounts/root");
    ASSERT_TRUE(del_online);
    EXPECT_EQ(del_online->status, 409);

    auto del_emp = client.Delete("/api/v1/accounts/emp1");
    ASSERT_TRUE(del_emp);
    EXPECT_EQ(del_emp->status, 204);
}

// ==================== Books Workflow & Slash-Containing ISBN ====================

TEST_F(HttpServerContractTest, BooksWorkflowSpecialIsbnAndValidation) {
    auto client = make_client();

    ASSERT_EQ(client
                  .Post("/api/v1/session/login",
                        json{{"userId", "root"}, {"password", "sjtu"}}.dump(),
                        "application/json")
                  ->status,
              200);

    // Modifying or importing before selecting a book returns 409 NO_SELECTED_BOOK
    auto no_sel_mod =
        client.Patch("/api/v1/books/selected", json{{"name", "Test"}}.dump(), "application/json");
    ASSERT_TRUE(no_sel_mod);
    EXPECT_EQ(no_sel_mod->status, 409);
    EXPECT_EQ(parse_body(no_sel_mod)["error"]["code"], "NO_SELECTED_BOOK");

    auto no_sel_imp = client.Post("/api/v1/books/selected/import",
                                  json{{"quantity", 5}, {"totalCost", "10.00"}}.dump(),
                                  "application/json");
    ASSERT_TRUE(no_sel_imp);
    EXPECT_EQ(no_sel_imp->status, 409);
    EXPECT_EQ(parse_body(no_sel_imp)["error"]["code"], "NO_SELECTED_BOOK");

    // Select creates a new book whose ISBN contains '/', '?', '#' (safe via JSON body)
    const std::string special_isbn = "978/01?a#b";
    auto sel = client.Post(
        "/api/v1/session/selected-book", json{{"isbn", special_isbn}}.dump(), "application/json");
    ASSERT_TRUE(sel);
    EXPECT_EQ(sel->status, 200);
    const auto sel_json = parse_body(sel);
    EXPECT_EQ(sel_json["session"]["selectedIsbn"], special_isbn);
    EXPECT_EQ(sel_json["book"]["isbn"], special_isbn);
    EXPECT_EQ(sel_json["book"]["price"], "0.00");
    EXPECT_EQ(sel_json["book"]["priceCents"], 0);

    // Invalid price (3 decimals) rejected with 400
    auto bad_price =
        client.Patch("/api/v1/books/selected", json{{"price", "1.234"}}.dump(), "application/json");
    ASSERT_TRUE(bad_price);
    EXPECT_EQ(bad_price->status, 400);

    // Empty PATCH rejected with 400
    auto empty_patch = client.Patch("/api/v1/books/selected", "{}", "application/json");
    ASSERT_TRUE(empty_patch);
    EXPECT_EQ(empty_patch->status, 400);

    // Modifying ISBN to its own existing value returns 409
    auto same_isbn = client.Patch(
        "/api/v1/books/selected", json{{"isbn", special_isbn}}.dump(), "application/json");
    ASSERT_TRUE(same_isbn);
    EXPECT_EQ(same_isbn->status, 409);

    // Valid metadata update + ISBN rename
    const std::string renamed_isbn = "978/02";
    auto mod = client.Patch("/api/v1/books/selected",
                            json{{"isbn", renamed_isbn},
                                 {"name", "SICP"},
                                 {"author", "Abelson"},
                                 {"keywords", "lisp|scheme|cs"},
                                 {"price", "88.50"}}
                                .dump(),
                            "application/json");
    ASSERT_TRUE(mod);
    EXPECT_EQ(mod->status, 200);
    const auto mod_json = parse_body(mod);
    EXPECT_EQ(mod_json["isbn"], renamed_isbn);
    EXPECT_EQ(mod_json["priceCents"], 8850);
    EXPECT_EQ(mod_json["price"], "88.50");
    EXPECT_EQ(mod_json["keywordList"], json::array({"lisp", "scheme", "cs"}));

    // Session stack reflects renamed ISBN
    auto sess = client.Get("/api/v1/session");
    ASSERT_TRUE(sess);
    EXPECT_EQ(parse_body(sess)["selectedIsbn"], renamed_isbn);

    // Import stock (zero totalCost fails with 400; valid import increases stock)
    auto bad_imp = client.Post("/api/v1/books/selected/import",
                               json{{"quantity", 5}, {"totalCost", "0"}}.dump(),
                               "application/json");
    ASSERT_TRUE(bad_imp);
    EXPECT_EQ(bad_imp->status, 400);

    auto imp = client.Post("/api/v1/books/selected/import",
                           json{{"quantity", 5}, {"totalCost", "200.00"}}.dump(),
                           "application/json");
    ASSERT_TRUE(imp);
    EXPECT_EQ(imp->status, 200);
    EXPECT_EQ(parse_body(imp)["stock"], 5);

    // Query filtering rules: multiple filters rejected (400), single keyword matches
    auto multi_q = client.Get("/api/v1/books?author=Abelson&name=SICP");
    ASSERT_TRUE(multi_q);
    EXPECT_EQ(multi_q->status, 400);

    auto kw_q = client.Get("/api/v1/books?keyword=scheme");
    ASSERT_TRUE(kw_q);
    EXPECT_EQ(kw_q->status, 200);
    ASSERT_EQ(parse_body(kw_q)["total"], 1);
    EXPECT_EQ(parse_body(kw_q)["books"][0]["isbn"], renamed_isbn);

    // Buy book: insufficient stock -> 409 INSUFFICIENT_STOCK, valid buy -> 200
    auto overbuy = client.Post("/api/v1/books/buy",
                               json{{"isbn", renamed_isbn}, {"quantity", 10}}.dump(),
                               "application/json");
    ASSERT_TRUE(overbuy);
    EXPECT_EQ(overbuy->status, 409);
    EXPECT_EQ(parse_body(overbuy)["error"]["code"], "INSUFFICIENT_STOCK");

    auto buy = client.Post("/api/v1/books/buy",
                           json{{"isbn", renamed_isbn}, {"quantity", 2}}.dump(),
                           "application/json");
    ASSERT_TRUE(buy);
    EXPECT_EQ(buy->status, 200);
    const auto buy_json = parse_body(buy);
    EXPECT_EQ(buy_json["totalCostCents"], 17700);
    EXPECT_EQ(buy_json["totalCost"], "177.00");
}

// ==================== Finance, Audit, Graceful Shutdown & Restart Persistence ====================

TEST_F(HttpServerContractTest, FinanceAuditAndPersistenceAcrossRestart) {
    {
        auto client = make_client();
        ASSERT_EQ(client
                      .Post("/api/v1/session/login",
                            json{{"userId", "root"}, {"password", "sjtu"}}.dump(),
                            "application/json")
                      ->status,
                  200);

        // Create an employee and perform employee-scoped operations
        ASSERT_EQ(client
                      .Post("/api/v1/accounts",
                            json{{"userId", "staff1"},
                                 {"password", "spw"},
                                 {"privilege", 3},
                                 {"username", "Staff_1"}}
                                .dump(),
                            "application/json")
                      ->status,
                  201);

        ASSERT_EQ(client
                      .Post("/api/v1/session/login",
                            json{{"userId", "staff1"}}.dump(),
                            "application/json")
                      ->status,
                  200);

        ASSERT_EQ(client
                      .Post("/api/v1/session/selected-book",
                            json{{"isbn", "BK-001"}}.dump(),
                            "application/json")
                      ->status,
                  200);
        ASSERT_EQ(
            client
                .Patch("/api/v1/books/selected",
                       json{{"name", "CLRS"}, {"author", "Cormen"}, {"price", "100.00"}}.dump(),
                       "application/json")
                ->status,
            200);
        ASSERT_EQ(client
                      .Post("/api/v1/books/selected/import",
                            json{{"quantity", 4}, {"totalCost", "250.00"}}.dump(),
                            "application/json")
                      ->status,
                  200);
        ASSERT_EQ(client
                      .Post("/api/v1/books/buy",
                            json{{"isbn", "BK-001"}, {"quantity", 3}}.dump(),
                            "application/json")
                      ->status,
                  200);

        // Employee is forbidden from finance/audit reports (403)
        auto emp_fin = client.Get("/api/v1/finance/report");
        ASSERT_TRUE(emp_fin);
        EXPECT_EQ(emp_fin->status, 403);

        // Pop back to root
        ASSERT_EQ(client.Post("/api/v1/session/logout", "", "application/json")->status, 200);

        // Finance summary: all, count=0 (isEmpty), count=1, count out-of-range (400)
        auto sum_all = client.Get("/api/v1/finance/summary");
        ASSERT_TRUE(sum_all);
        EXPECT_EQ(sum_all->status, 200);
        const auto sum_all_json = parse_body(sum_all);
        EXPECT_FALSE(sum_all_json["isEmpty"].get<bool>());
        EXPECT_TRUE(sum_all_json["count"].is_null());
        EXPECT_EQ(sum_all_json["income"], "300.00");
        EXPECT_EQ(sum_all_json["cost"], "250.00");

        auto sum_zero = client.Get("/api/v1/finance/summary?count=0");
        ASSERT_TRUE(sum_zero);
        EXPECT_EQ(sum_zero->status, 200);
        EXPECT_TRUE(parse_body(sum_zero)["isEmpty"].get<bool>());

        auto sum_one = client.Get("/api/v1/finance/summary?count=1");
        ASSERT_TRUE(sum_one);
        EXPECT_EQ(sum_one->status, 200);
        EXPECT_EQ(parse_body(sum_one)["income"], "300.00");
        EXPECT_EQ(parse_body(sum_one)["cost"], "0.00");

        auto sum_overflow = client.Get("/api/v1/finance/summary?count=10");
        ASSERT_TRUE(sum_overflow);
        EXPECT_EQ(sum_overflow->status, 400);

        // Employee report contains only {3} staff1 activities
        auto emp_rep = client.Get("/api/v1/reports/employees");
        ASSERT_TRUE(emp_rep);
        EXPECT_EQ(emp_rep->status, 200);
        const auto emp_rep_json = parse_body(emp_rep);
        EXPECT_GT(emp_rep_json["totalOperationCount"].get<int>(), 0);
        ASSERT_EQ(emp_rep_json["employees"].size(), 1U);
        EXPECT_EQ(emp_rep_json["employees"][0]["operatorId"], "staff1");

        // Graceful shutdown via HTTP endpoint
        auto shutdown = client.Post("/api/v1/system/shutdown", "", "application/json");
        ASSERT_TRUE(shutdown);
        EXPECT_EQ(shutdown->status, 200);
        EXPECT_EQ(parse_body(shutdown)["status"], "shutting_down");
    }

    // Wait for server thread to exit cleanly after HTTP shutdown
    if (server_thread_.joinable()) {
        server_thread_.join();
    }

    // Verify file count respects the <= 20 course constraint
    std::size_t file_count = 0;
    for (const auto& entry : fs::recursive_directory_iterator(data_dir_)) {
        if (entry.is_regular_file()) {
            ++file_count;
        }
    }
    EXPECT_LE(file_count, 20U);

    // Restart fresh server against the same data directory and verify persistence
    restart_server();
    auto client = make_client();

    // Session stack resets on restart
    auto after_restart_sess = client.Get("/api/v1/session");
    ASSERT_TRUE(after_restart_sess);
    EXPECT_EQ(parse_body(after_restart_sess)["depth"], 0);

    ASSERT_EQ(client
                  .Post("/api/v1/session/login",
                        json{{"userId", "root"}, {"password", "sjtu"}}.dump(),
                        "application/json")
                  ->status,
              200);

    auto books = client.Get("/api/v1/books?isbn=BK-001");
    ASSERT_TRUE(books);
    ASSERT_EQ(parse_body(books)["total"], 1);
    EXPECT_EQ(parse_body(books)["books"][0]["stock"], 1);
    EXPECT_EQ(parse_body(books)["books"][0]["price"], "100.00");

    auto fin_rep = client.Get("/api/v1/finance/report");
    ASSERT_TRUE(fin_rep);
    const auto fin_json = parse_body(fin_rep);
    EXPECT_EQ(fin_json["totalIncome"], "300.00");
    EXPECT_EQ(fin_json["totalCost"], "250.00");
    EXPECT_EQ(fin_json["netProfit"], "50.00");
    EXPECT_EQ(fin_json["totalRecordCount"], 2);

    auto sys_log = client.Get("/api/v1/logs/system");
    ASSERT_TRUE(sys_log);
    const auto log_json = parse_body(sys_log);
    EXPECT_FALSE(log_json["operationLogs"].empty());
    EXPECT_EQ(log_json["financeLogs"].size(), 2U);
}

// ==================== UTF-8 Chinese Books & Percent-Encoded Query Filters ====================

TEST_F(HttpServerContractTest, ChineseUtf8BooksAndPercentEncodedQueries) {
    auto client = make_client();

    ASSERT_EQ(client
                  .Post("/api/v1/session/login",
                        json{{"userId", "root"}, {"password", "sjtu"}}.dump(),
                        "application/json")
                  ->status,
              200);

    // Select a book and update metadata with Chinese Han ideographs, 4-byte Ext G '𰻝',
    // and all 5 allowed special symbols ('·', '—', '（', '）', '：').
    const std::string biang = "\xF0\xB0\xBB\x9D";
    const std::string cn_name = "三体（典藏版）：地球往事—刘慈欣·著";
    const std::string cn_author = "刘慈欣";
    const std::string cn_keywords = "科幻|" + biang + "|硬科幻";

    ASSERT_EQ(client
                  .Post("/api/v1/session/selected-book",
                        json{{"isbn", "978-cn-http"}}.dump(),
                        "application/json")
                  ->status,
              200);

    auto mod = client.Patch(
        "/api/v1/books/selected",
        json{
            {"name", cn_name}, {"author", cn_author}, {"keywords", cn_keywords}, {"price", "68.00"}}
            .dump(),
        "application/json");
    ASSERT_TRUE(mod);
    EXPECT_EQ(mod->status, 200);
    const auto mod_json = parse_body(mod);
    EXPECT_EQ(mod_json["name"], cn_name);
    EXPECT_EQ(mod_json["author"], cn_author);
    EXPECT_EQ(mod_json["keywords"], cn_keywords);
    EXPECT_EQ(mod_json["keywordList"], json::array({"科幻", biang, "硬科幻"}));

    // Percent-encoded UTF-8 query filters for name, author, and 4-byte keyword.
    auto by_name = client.Get(httplib::append_query_params("/api/v1/books", {{"name", cn_name}}));
    ASSERT_TRUE(by_name);
    EXPECT_EQ(by_name->status, 200);
    ASSERT_EQ(parse_body(by_name)["total"], 1);
    EXPECT_EQ(parse_body(by_name)["books"][0]["isbn"], "978-cn-http");

    auto by_author =
        client.Get(httplib::append_query_params("/api/v1/books", {{"author", cn_author}}));
    ASSERT_TRUE(by_author);
    EXPECT_EQ(by_author->status, 200);
    ASSERT_EQ(parse_body(by_author)["total"], 1);

    auto by_kw = client.Get(httplib::append_query_params("/api/v1/books", {{"keyword", biang}}));
    ASSERT_TRUE(by_kw);
    EXPECT_EQ(by_kw->status, 200);
    ASSERT_EQ(parse_body(by_kw)["total"], 1);

    // 60 four-byte Han code points (240 UTF-8 bytes) accepted; 61 rejected with 400.
    std::string sixty_biang;
    for (int i = 0; i < 60; ++i) {
        sixty_biang += biang;
    }
    auto ok_60 = client.Patch(
        "/api/v1/books/selected", json{{"name", sixty_biang}}.dump(), "application/json");
    ASSERT_TRUE(ok_60);
    EXPECT_EQ(ok_60->status, 200);
    EXPECT_EQ(parse_body(ok_60)["name"], sixty_biang);

    auto bad_61 = client.Patch(
        "/api/v1/books/selected", json{{"name", sixty_biang + biang}}.dump(), "application/json");
    ASSERT_TRUE(bad_61);
    EXPECT_EQ(bad_61->status, 400);

    // Disallowed punctuation, non-Han scripts, spaces, and Chinese account IDs return 400.
    EXPECT_EQ(
        client
            .Patch("/api/v1/books/selected", json{{"name", "《三体》"}}.dump(), "application/json")
            ->status,
        400);
    EXPECT_EQ(client
                  .Patch("/api/v1/books/selected",
                         json{{"author", "こんにちは"}}.dump(),
                         "application/json")
                  ->status,
              400);
    EXPECT_EQ(
        client.Patch("/api/v1/books/selected", json{{"name", "三体 2"}}.dump(), "application/json")
            ->status,
        400);
    EXPECT_EQ(
        client
            .Post("/api/v1/accounts/register",
                  json{{"userId", "中文账号"}, {"password", "pass1"}, {"username", "User"}}.dump(),
                  "application/json")
            ->status,
        400);
}
