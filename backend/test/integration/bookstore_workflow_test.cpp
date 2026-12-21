#include "bookstore/account_manager.h"
#include "bookstore/book_manager.h"
#include "bookstore/log_manager.h"
#include "bookstore/parser.h"
#include "bookstore/session_context.h"
#include "bookstore/types.h"

#include <cstddef>
#include <filesystem>
#include <gtest/gtest.h>
#include <iostream>
#include <memory>
#include <sstream>
#include <streambuf>
#include <string>
#include <string_view>

namespace fs = std::filesystem;

namespace {

/**
 * @brief RAII scope guard that redirects std::cin and std::cout for CLI workflow tests
 */
class StdioRedirectGuard {
private:
    std::streambuf* old_cin_buf_;
    std::streambuf* old_cout_buf_;

public:
    StdioRedirectGuard(std::istream& input, std::ostream& output)
        : old_cin_buf_(std::cin.rdbuf(input.rdbuf())),
          old_cout_buf_(std::cout.rdbuf(output.rdbuf())) {
        std::cin.clear();
        std::cout.clear();
    }

    StdioRedirectGuard(const StdioRedirectGuard&) = delete;
    StdioRedirectGuard& operator=(const StdioRedirectGuard&) = delete;

    ~StdioRedirectGuard() {
        std::cin.rdbuf(old_cin_buf_);
        std::cin.clear();
        std::cout.rdbuf(old_cout_buf_);
        std::cout.clear();
    }
};

} // namespace

/**
 * @brief Full-stack non-log integration test fixture
 *
 * Wires SessionContext, AccountManager, BookManager, stub LogManager, and Parser
 * against an isolated temporary directory to exercise CLI parsing, cross-module
 * state synchronization, error isolation, and multi-restart persistence without
 * invoking log/finance commands.
 */
class BookstoreWorkflowIntegrationTest : public ::testing::Test {
protected:
    fs::path test_dir_;

    std::string account_db_path_;
    std::string book_db_path_;
    std::string log_db_path_;

    std::unique_ptr<bookstore::SessionContext> session_context_;
    std::unique_ptr<bookstore::LogManager> log_manager_;
    std::unique_ptr<bookstore::AccountManager> account_manager_;
    std::unique_ptr<bookstore::BookManager> book_manager_;

    /**
     * @brief Destroy and recreate all runtime components while preserving disk files
     */
    void reset_runtime() {
        book_manager_.reset();
        account_manager_.reset();
        log_manager_.reset();
        session_context_.reset();

        session_context_ = std::make_unique<bookstore::SessionContext>();

        log_manager_ = std::make_unique<bookstore::LogManager>(log_db_path_, *session_context_);

        account_manager_ = std::make_unique<bookstore::AccountManager>(
            account_db_path_, *session_context_, *log_manager_);

        book_manager_ = std::make_unique<bookstore::BookManager>(
            book_db_path_, *session_context_, *log_manager_);
    }

    /**
     * @brief Feed a CLI command script into Parser via injected streams and return exact output
     */
    std::string run_cli(std::string_view script) {
        std::istringstream input{std::string(script)};
        std::ostringstream output{};

        bookstore::Parser parser(*account_manager_, *book_manager_, *log_manager_, input, output);
        parser.parse_input();

        return output.str();
    }

    /**
     * @brief Count regular runtime files created under test_dir_
     */
    std::size_t count_runtime_files() const {
        std::size_t count = 0;

        for (const auto& entry : fs::recursive_directory_iterator(test_dir_)) {
            if (entry.is_regular_file()) {
                ++count;
            }
        }

        return count;
    }

    void SetUp() override {
        const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
        const std::string test_name = info != nullptr ? info->name() : "default";

        test_dir_ = fs::temp_directory_path() / "bookstore_workflow_integration_test" / test_name;

        fs::remove_all(test_dir_);
        fs::create_directories(test_dir_);

        account_db_path_ = (test_dir_ / "accounts").string();
        book_db_path_ = (test_dir_ / "books").string();
        log_db_path_ = (test_dir_ / "log").string();

        reset_runtime();
    }

    void TearDown() override {
        book_manager_.reset();
        account_manager_.reset();
        log_manager_.reset();
        session_context_.reset();

        fs::remove_all(test_dir_);
    }
};

// ==================== End-to-End Catalog, Query & Purchase ====================

TEST_F(BookstoreWorkflowIntegrationTest, EndToEndCatalogQueryAndPurchaseWorkflow) {
    const std::string output = run_cli(
        "su root sjtu\n"
        "useradd emp1 emp1pass 3 AliceEmp\n"
        "register cust1 cust1pass BobCust\n"
        "su emp1\n"
        "select 978-2\n"
        "modify -name=\"Algorithms\" -author=\"CLRS\" -keyword=\"cs|algo|math\" -price=89.5\n"
        "import 10 500.00\n"
        "select 978-10\n"
        "modify -name=\"Compilers\" -author=\"Aho\" -keyword=\"cs|dragon\" -price=120.00\n"
        "import 5 300.00\n"
        "select 978-1\n"
        "modify -name=\"Algorithms\" -author=\"CLRS\" -keyword=\"algo|graph\" -price=0\n"
        "import 4 10.00\n"
        "logout\n"
        "logout\n"
        "su cust1 cust1pass\n"
        "show\n"
        "show -name=\"Algorithms\"\n"
        "show -author=\"CLRS\"\n"
        "show -keyword=\"cs\"\n"
        "show -ISBN=978-10\n"
        "show -keyword=\"missing\"\n"
        "buy 978-2 3\n"
        "buy 978-1 2\n"
        "show -ISBN=978-2\n"
        "show -ISBN=978-1\n");

    const std::string book1 = "978-1\tAlgorithms\tCLRS\talgo|graph\t0.00\t4\n";
    const std::string book10 = "978-10\tCompilers\tAho\tcs|dragon\t120.00\t5\n";
    const std::string book2 = "978-2\tAlgorithms\tCLRS\tcs|algo|math\t89.50\t10\n";

    const std::string expected = book1 + book10 + book2 + // show
                                 book1 + book2 +          // show -name="Algorithms"
                                 book1 + book2 +          // show -author="CLRS"
                                 book10 + book2 +         // show -keyword="cs"
                                 book10 +                 // show -ISBN=978-10
                                 "\n" +                   // show -keyword="missing"
                                 "268.50\n" +             // buy 978-2 3
                                 "0.00\n" +               // buy 978-1 2
                                 "978-2\tAlgorithms\tCLRS\tcs|algo|math\t89.50\t7\n" +
                                 "978-1\tAlgorithms\tCLRS\talgo|graph\t0.00\t2\n";

    EXPECT_EQ(output, expected);
}

// ==================== Nested Sessions & Cross-Frame ISBN Rename ====================

TEST_F(BookstoreWorkflowIntegrationTest, NestedSessionIsolationAndCrossFrameIsbnRename) {
    const std::string output = run_cli(
        // Frame 1: root selects and initializes bookA.
        "su root sjtu\n"
        "useradd emp1 emp1pass 3 EmpOne\n"
        "useradd emp2 emp2pass 3 EmpTwo\n"
        "select bookA\n"
        "modify -name=\"SharedTitle\" -author=\"Writer\" -keyword=\"k1|k2\" -price=15.00\n"
        "import 10 50\n"

        // Frame 2: same account logs in again -> new frame has no selected book.
        "su root sjtu\n"
        "modify -price=20.00\n"
        "import 1 1\n"
        "select bookB\n"
        "modify -name=\"OtherTitle\" -author=\"OtherWriter\" -keyword=\"other\" -price=20.00\n"
        "import 5 25\n"

        // Frame 3: emp1 logs in (no selection initially) and selects bookA.
        "su emp1 emp1pass\n"
        "import 1 1\n"
        "select bookA\n"

        // Frame 4: emp2 selects bookA and renames ISBN + updates metadata.
        "su emp2 emp2pass\n"
        "select bookA\n"
        "modify -ISBN=bookA_new -name=\"RenamedTitle\" -keyword=\"k2|k3\"\n"

        // Pop Frame 4 -> Frame 3 (emp1) must now track bookA_new.
        "logout\n"
        "import 4 20\n"

        // Pop Frame 3 -> Frame 2 (root) must still track bookB.
        "logout\n"
        "import 3 15\n"

        // Pop Frame 2 -> Frame 1 (root) must now track bookA_new.
        "logout\n"
        "modify -price=18.25\n"

        // Verify queries on old/new ISBN and secondary indexes.
        "show -ISBN=bookA\n"
        "show -name=\"SharedTitle\"\n"
        "show -keyword=\"k1\"\n"
        "show -name=\"RenamedTitle\"\n"
        "show -keyword=\"k2\"\n"
        "show -keyword=\"k3\"\n"
        "show\n"

        // Freed old ISBN can be reused to create a fresh empty book.
        "select bookA\n"
        "show -ISBN=bookA\n");

    const std::string renamed = "bookA_new\tRenamedTitle\tWriter\tk2|k3\t18.25\t14\n";
    const std::string book_b = "bookB\tOtherTitle\tOtherWriter\tother\t20.00\t8\n";

    const std::string expected = "Invalid\n"                 // Frame 2 modify before select
                                 "Invalid\n"                 // Frame 2 import before select
                                 "Invalid\n"                 // Frame 3 import before select
                                 "\n"                        // show -ISBN=bookA
                                 "\n"                        // show -name="SharedTitle"
                                 "\n"                        // show -keyword="k1"
                                 + renamed                   // show -name="RenamedTitle"
                                 + renamed                   // show -keyword="k2"
                                 + renamed                   // show -keyword="k3"
                                 + renamed + book_b          // show
                                 + "bookA\t\t\t\t0.00\t0\n"; // reused ISBN bookA

    EXPECT_EQ(output, expected);
}

// ==================== CLI Syntax, Privilege & Error Isolation ====================

TEST_F(BookstoreWorkflowIntegrationTest, CliValidationPrivilegeAndErrorIsolation) {
    const std::string output = run_cli(
        // Whitespace-only lines are legal and produce no output.
        "\n"
        "    \n"
        "   \r\n"

        // Guest {0} cannot run privileged commands.
        "show\n"
        "logout\n"
        "select 001\n"
        "unknowncmd\n"

        // Leading/trailing/multiple spaces and CRLF are accepted.
        "   su   root    sjtu   \r\n"
        "useradd emp1 emp1pass 3 EmpOne\n"
        "register cust1 cust1pass CustOne\n"

        // Wrong password must fail even when current privilege > target privilege.
        "su emp1 wrongpass\n"

        // Initialize two valid books.
        "select 001\n"
        "modify -name=\"Alpha\" -author=\"AuthA\" -keyword=\"k1|k2\" -price=10.05\n"
        "import 5 20.00\n"
        "select 002\n"
        "modify -name=\"Beta\" -author=\"AuthB\" -keyword=\"k2|k3\" -price=25.00\n"
        "import 3 30.00\n"

        // Re-select 001 and exercise invalid syntax / option / domain failures.
        "select 001\n"
        "modify\n"
        "modify -ISBN=\n"
        "modify -name=\"\"\n"
        "modify -name=NoQuotes\n"
        "modify -ISBN=123456789012345678901\n"
        "modify -price=\"10.00\"\n"
        "modify -name=\"Dup\" -name=\"Dup2\"\n"
        "modify -keyword=\"a|a\"\n"
        "modify -keyword=\"a||b\"\n"
        "modify -price=-1\n"
        "modify -ISBN=001 -name=\"Corrupted\"\n"
        "modify -ISBN=002 -name=\"Corrupted\" -author=\"Corrupted\" -keyword=\"bad\" -price=99\n"
        "import 0 10.00\n"
        "import 5 0.00\n"
        "show -ISBN=001 -name=\"Alpha\"\n"
        "show -keyword=\"k1|k2\"\n"
        "show -name=\"\"\n"
        "buy 001 0\n"
        "buy 001 6\n"
        "buy missing 1\n"

        // Customer {1} restrictions.
        "su cust1\n"
        "select 003\n"
        "modify -price=1.00\n"
        "import 1 1\n"
        "useradd c2 c2pass 1 C2\n"
        "delete emp1\n"
        "buy 001 1\n"
        "show\n");

    const std::string expected = "Invalid\n" // guest show
                                 "Invalid\n" // guest logout
                                 "Invalid\n" // guest select
                                 "Invalid\n" // unknowncmd
                                 "Invalid\n" // su emp1 wrongpass
                                 "Invalid\n" // bare modify
                                 "Invalid\n" // empty -ISBN=
                                 "Invalid\n" // empty -name=""
                                 "Invalid\n" // unquoted -name
                                 "Invalid\n" // ISBN length > 20
                                 "Invalid\n" // quoted -price
                                 "Invalid\n" // duplicate -name option
                                 "Invalid\n" // duplicate keyword segment
                                 "Invalid\n" // empty keyword segment
                                 "Invalid\n" // negative price
                                 "Invalid\n" // modify same ISBN (must remain atomic)
                                 "Invalid\n" // modify duplicate ISBN (must remain atomic)
                                 "Invalid\n" // import quantity 0
                                 "Invalid\n" // import total_cost 0
                                 "Invalid\n" // show multiple filters
                                 "Invalid\n" // show multi-keyword
                                 "Invalid\n" // show empty name
                                 "Invalid\n" // buy quantity 0
                                 "Invalid\n" // buy insufficient stock
                                 "Invalid\n" // buy missing book
                                 "Invalid\n" // customer select
                                 "Invalid\n" // customer modify
                                 "Invalid\n" // customer import
                                 "Invalid\n" // customer useradd
                                 "Invalid\n" // customer delete
                                 "10.05\n" // buy 001 1 (verifies cent zero-padding & intact price)
                                 "001\tAlpha\tAuthA\tk1|k2\t10.05\t4\n"
                                 "002\tBeta\tAuthB\tk2|k3\t25.00\t3\n";

    EXPECT_EQ(output, expected);
}

// ==================== Quit / Exit Termination Semantics ====================

TEST_F(BookstoreWorkflowIntegrationTest, QuitAndExitStopCommandProcessing) {
    const std::string run1_out = run_cli("su root sjtu\n"
                                         "select kept\n"
                                         "   quit   \n"
                                         "select unreachable\n"
                                         "show\n");

    EXPECT_EQ(run1_out, "");

    reset_runtime();

    const std::string run2_out = run_cli("su root sjtu\n"
                                         "exit extra_arg\n"
                                         "show\n"
                                         "exit\n"
                                         "select also_unreachable\n"
                                         "show\n");

    EXPECT_EQ(run2_out,
              "Invalid\n"
              "kept\t\t\t\t0.00\t0\n");
}

// ==================== Account Lifecycle Across Modules ====================

TEST_F(BookstoreWorkflowIntegrationTest, AccountPasswordAndOnlineDeleteWithBooks) {
    const std::string output = run_cli(
        "su root sjtu\n"
        "useradd emp1 emp_old 3 EmpOne\n"
        "register cust1 cust_old CustOne\n"

        // Employee cannot create {3} or {7} accounts, nor omit current password in passwd.
        "su emp1\n"
        "useradd emp2 p 3 EmpTwo\n"
        "useradd adm2 p 7 AdmTwo\n"
        "passwd cust1 emp_bypass\n"

        // Employee creates and stocks a book.
        "select b1\n"
        "modify -name=\"Manual\" -author=\"Staff\" -keyword=\"guide\" -price=5.01\n"
        "import 3 10.00\n"

        // Admin logs in on top of emp1: cannot delete emp1 while emp1 is still on stack.
        "su root sjtu\n"
        "delete emp1\n"

        // Admin resets cust1's password without providing cust1's current password.
        "passwd cust1 cust_reset\n"

        // Pop nested root and emp1 so emp1 is no longer logged in; outer root remains logged in.
        "logout\n"
        "logout\n"
        "delete emp1\n"
        "su emp1 emp_old\n"
        "logout\n"

        // Old customer password fails; reset password works, then customer updates own password.
        "su cust1 cust_old\n"
        "su cust1 cust_reset\n"
        "passwd cust1 wrong_cur cust_final\n"
        "passwd cust1 cust_reset cust_final\n"

        // Books created by the deleted employee remain intact and purchasable.
        "buy b1 2\n"
        "show -keyword=\"guide\"\n");

    const std::string expected = "Invalid\n" // emp1 useradd {3}
                                 "Invalid\n" // emp1 useradd {7}
                                 "Invalid\n" // emp1 passwd without current password
                                 "Invalid\n" // root delete online emp1
                                 "Invalid\n" // su deleted emp1
                                 "Invalid\n" // su cust1 with old password
                                 "Invalid\n" // cust1 passwd with wrong current password
                                 "10.02\n"   // buy b1 2 (5.01 * 2)
                                 "b1\tManual\tStaff\tguide\t5.01\t1\n";

    EXPECT_EQ(output, expected);
}

// ==================== Multi-Restart Persistence & File Count ====================

TEST_F(BookstoreWorkflowIntegrationTest, MultiRestartPersistenceAndFileCountLimit) {
    // Run 1: mutate accounts, books, secondary indexes, and exit at EOF with active sessions.
    const std::string run1_out = run_cli(
        "su root sjtu\n"
        "passwd root sjtu newroot\n"
        "useradd emp1 emp1pass 3 EmpOne\n"
        "register cust1 cust1pass CustOne\n"
        "su emp1\n"
        "select 100\n"
        "modify -name=\"Shared\" -author=\"SharedAuth\" -keyword=\"common|old\" -price=12.34\n"
        "import 10 80.00\n"
        "select 200\n"
        "modify -name=\"Shared\" -author=\"SharedAuth\" -keyword=\"common|keep\" -price=30.00\n"
        "import 5 100.00\n"
        "select 100\n"
        "modify -ISBN=150 -keyword=\"common|fresh\"\n"
        "buy 150 2\n");

    ASSERT_EQ(run1_out, "24.68\n");

    // Simulate first process restart.
    reset_runtime();

    // Run 2: sessions must be cleared; persisted accounts, books, and indexes must be intact.
    const std::string run2_out = run_cli("show\n"
                                         "logout\n"
                                         "su root sjtu\n"
                                         "su root newroot\n"
                                         "modify -price=1.00\n"
                                         "show\n"
                                         "show -ISBN=100\n"
                                         "show -keyword=\"old\"\n"
                                         "show -keyword=\"fresh\"\n"
                                         "show -keyword=\"common\"\n"
                                         "show -name=\"Shared\"\n"
                                         "show -author=\"SharedAuth\"\n"
                                         "select 150\n"
                                         "modify -price=20.00\n"
                                         "buy 200 1\n"
                                         "quit\n"
                                         "select never_created\n");

    const std::string book150_v1 = "150\tShared\tSharedAuth\tcommon|fresh\t12.34\t8\n";
    const std::string book200_v1 = "200\tShared\tSharedAuth\tcommon|keep\t30.00\t5\n";

    const std::string expected_run2 = "Invalid\n" // show while guest after restart
                                      "Invalid\n" // logout while guest after restart
                                      "Invalid\n" // old root password after restart
                                      "Invalid\n" // modify without selection after restart
                                      + book150_v1 + book200_v1 // show
                                      + "\n"                    // show -ISBN=100
                                      + "\n"                    // show -keyword="old"
                                      + book150_v1              // show -keyword="fresh"
                                      + book150_v1 + book200_v1 // show -keyword="common"
                                      + book150_v1 + book200_v1 // show -name="Shared"
                                      + book150_v1 + book200_v1 // show -author="SharedAuth"
                                      + "30.00\n";              // buy 200 1

    EXPECT_EQ(run2_out, expected_run2);

    // Simulate second process restart and verify Run 2 mutations persisted.
    reset_runtime();

    const std::string run3_out = run_cli("su cust1 cust1pass\n"
                                         "show\n");

    EXPECT_EQ(run3_out,
              "150\tShared\tSharedAuth\tcommon|fresh\t20.00\t8\n"
              "200\tShared\tSharedAuth\tcommon|keep\t30.00\t4\n");

    // Verify hard specification limit: runtime data files must not exceed 20.
    EXPECT_LE(count_runtime_files(), 20U);
}

// ==================== CLI Formatting & Stream Injection ====================

TEST_F(BookstoreWorkflowIntegrationTest, CliFormattingAndStreamInjection) {
    // Verify injected streams receive all formatted CLI output without writing to std::cout.
    std::istringstream dummy_cin{};
    std::ostringstream captured_cout{};
    std::string injected_output{};

    {
        StdioRedirectGuard guard(dummy_cin, captured_cout);
        injected_output =
            run_cli("su root sjtu\n"
                    "show\n"
                    "show -ISBN=missing\n"
                    "select 001\n"
                    "select 002\n"
                    "modify -name=\"Book\" -price=0.01\n"
                    "select 003\n"
                    "modify -author=\"Author\" -price=0.10\n"
                    "select 004\n"
                    "modify -name=\"Dollar\" -price=1.00\n"
                    "select 005\n"
                    "modify -name=\"Full\" -author=\"Auth\" -keyword=\"k1|k2\" -price=123.45\n"
                    "import 2 10.00\n"
                    "show\n"
                    "buy 005 2\n"
                    "buy 005 1\n");
    }

    EXPECT_EQ(captured_cout.str(), "");
    EXPECT_EQ(injected_output,
              "\n"
              "\n"
              "001\t\t\t\t0.00\t0\n"
              "002\tBook\t\t\t0.01\t0\n"
              "003\t\tAuthor\t\t0.10\t0\n"
              "004\tDollar\t\t\t1.00\t0\n"
              "005\tFull\tAuth\tk1|k2\t123.45\t2\n"
              "246.90\n"
              "Invalid\n");

    // Verify default constructor arguments bind to std::cin and std::cout.
    std::istringstream default_in("show -ISBN=005\n");
    std::ostringstream default_out{};
    {
        StdioRedirectGuard guard(default_in, default_out);
        bookstore::Parser default_parser(*account_manager_, *book_manager_, *log_manager_);
        default_parser.parse_input();
    }

    EXPECT_EQ(default_out.str(), "005\tFull\tAuth\tk1|k2\t123.45\t0\n");
}

// ==================== Log & Report End-to-End Workflow ====================

TEST_F(BookstoreWorkflowIntegrationTest, FinanceAndAuditReportsAcrossRolesAndRestarts) {
    // Capture std::cout to verify show finance / report / log all write strictly to injected out_.
    std::istringstream dummy_cin{};
    std::ostringstream captured_cout{};
    std::string run1_out{};

    {
        StdioRedirectGuard guard(dummy_cin, captured_cout);
        run1_out = run_cli(
            // Guest cannot access any finance/log command.
            "show finance\n"
            "report finance\n"
            "report employee\n"
            "log\n"

            // Empty finance state checks as admin.
            "su root sjtu\n"
            "show finance\n"
            "show finance 0\n"
            "show finance 1\n"

            // Create two employees and one customer, plus a failed command that must not be logged.
            "useradd emp_b p1 3 EmpB\n"
            "useradd emp_a p2 3 EmpA\n"
            "register cust1 p3 CustOne\n"
            "useradd emp_a dup 3 DupEmp\n"

            // emp_b imports a book; emp_a creates another book and adds a customer.
            "su emp_b\n"
            "select 978-1\n"
            "modify -name=\"Systems\" -price=40.00\n"
            "import 5 100.00\n"
            "report finance\n"
            "logout\n"

            "su emp_a\n"
            "select 978-2\n"
            "modify -name=\"Networks\" -price=60.00\n"
            "import 2 50.00\n"
            "useradd cust2 p4 1 CustTwo\n"
            "logout\n"

            // Customer buys books (one failing buy must not be logged).
            "su cust1\n"
            "buy 978-1 2\n"
            "buy 978-2 1\n"
            "buy 978-2 99\n"
            "show finance\n"
            "logout\n"

            // Admin verifies show finance (full and tail).
            "show finance\n"
            "show finance 2\n");
    }

    EXPECT_EQ(captured_cout.str(), "");
    EXPECT_EQ(run1_out,
              "Invalid\n"       // guest show finance
              "Invalid\n"       // guest report finance
              "Invalid\n"       // guest report employee
              "Invalid\n"       // guest log
              "+ 0.00 - 0.00\n" // bare show finance with 0 records
              "\n"              // show finance 0
              "Invalid\n"       // show finance 1 when 0 records
              "Invalid\n"       // duplicate useradd emp_a
              "Invalid\n"       // employee report finance
              "80.00\n"         // buy 978-1 2
              "60.00\n"         // buy 978-2 1
              "Invalid\n"       // buy 978-2 99 (insufficient stock)
              "Invalid\n"       // customer show finance
              "+ 140.00 - 150.00\n"
              "+ 140.00 - 0.00\n");

    // Restart and verify persisted structured reports & CLI report outputs.
    reset_runtime();

    const std::string report_out = run_cli("su root sjtu\n"
                                           "report finance\n"
                                           "report employee\n"
                                           "log\n");

    // Verify CLI output contains key structured sections and values.
    EXPECT_NE(report_out.find("Finance Report"), std::string::npos);
    EXPECT_NE(report_out.find("Records      : 4"), std::string::npos);
    EXPECT_NE(report_out.find("Total Income : + 140.00"), std::string::npos);
    EXPECT_NE(report_out.find("Total Cost   : - 150.00"), std::string::npos);
    EXPECT_NE(report_out.find("Net Profit   : -10.00"), std::string::npos);

    EXPECT_NE(report_out.find("Employee Report"), std::string::npos);
    EXPECT_NE(report_out.find("Employees        : 2"), std::string::npos);
    EXPECT_NE(report_out.find("Total Operations : 9"), std::string::npos);
    EXPECT_NE(report_out.find("[Employee: emp_a | Operations: 5]"), std::string::npos);
    EXPECT_NE(report_out.find("[Employee: emp_b | Operations: 4]"), std::string::npos);

    EXPECT_NE(report_out.find("System Log"), std::string::npos);
    EXPECT_NE(report_out.find("[Finance Logs: 4]"), std::string::npos);

    // Verify structured LogManager API consistency directly (session is still logged in as root).
    const bookstore::SystemLog full_log = log_manager_->show_log();
    const bookstore::FinanceReport fin_report = log_manager_->report_finance();
    const bookstore::EmployeeReport emp_report = log_manager_->report_employee();

    EXPECT_EQ(fin_report.total_record_count, 4U);
    EXPECT_EQ(fin_report.total_income, 14000);
    EXPECT_EQ(fin_report.total_cost, 15000);
    EXPECT_EQ(fin_report.net_profit, -1000);
    EXPECT_EQ(fin_report.finance_logs, full_log.finance_logs);

    ASSERT_EQ(emp_report.employees.size(), 2U);
    EXPECT_EQ(emp_report.total_operation_count, 9U);
    EXPECT_EQ(emp_report.employees[0].operator_id, bookstore::UserId("emp_a"));
    EXPECT_EQ(emp_report.employees[0].operation_count, 5U);
    EXPECT_EQ(emp_report.employees[1].operator_id, bookstore::UserId("emp_b"));
    EXPECT_EQ(emp_report.employees[1].operation_count, 4U);

    // All roles {0}, {1}, {3}, {7} must be represented in show_log() and strictly ordered by log_id.
    EXPECT_EQ(full_log.operation_logs.size(), 20U);
    for (std::size_t i = 0; i < full_log.operation_logs.size(); ++i) {
        EXPECT_EQ(full_log.operation_logs[i].log_id, static_cast<std::uint64_t>(i + 1));
    }

    // Verify runtime file count stays within hard <= 20 limit (exact 14 files with operation_db).
    EXPECT_EQ(count_runtime_files(), 14U);
    EXPECT_LE(count_runtime_files(), 20U);
}

// ==================== UTF-8 Chinese Input End-to-End Workflow ====================

TEST_F(BookstoreWorkflowIntegrationTest, ChineseUtf8CatalogWorkflowAndPersistence) {
    const std::string biang = "\xF0\xB0\xBB\x9D"; // 𰻝 (U+30EDD, CJK Extension G)
    const std::string max_60_han = [&]() {
        std::string s;
        for (int i = 0; i < 60; ++i) {
            s += biang;
        }
        return s;
    }();
    const std::string over_61_han = max_60_han + biang;

    const std::string run1_out =
        run_cli("su root sjtu\n"
                "select 978-cn-001\n"
                "modify -name=\"三体（典藏版）：地球往事—刘慈欣·著\" -author=\"刘慈欣\" "
                "-keyword=\"科幻|" +
                biang +
                "|硬科幻\" -price=59.90\n"
                "import 3 100.00\n"
                "select 978-cn-002\n"
                "modify -name=\"" +
                max_60_han +
                "\" -author=\"加西亚·马尔克斯\" -keyword=\"拉美文学\" -price=40.00\n"
                // Invalid Chinese/UTF-8 inputs must fail cleanly without corrupting catalog.
                "modify -name=\"" +
                over_61_han +
                "\"\n"
                "modify -name=\"《三体》\"\n"
                "modify -author=\"こんにちは\"\n"
                "modify -keyword=\"한국어\"\n"
                "modify -name=\"\xE4\xB8\"\n"
                "\x80\n"
                "register 中文用户 pass123 User\n"
                "show -name=\"三体（典藏版）：地球往事—刘慈欣·著\"\n"
                "show -author=\"刘慈欣\"\n"
                "show -keyword=\"" +
                biang +
                "\"\n"
                "buy 978-cn-001 2\n");

    EXPECT_EQ(run1_out,
              "Invalid\n"
              "Invalid\n"
              "Invalid\n"
              "Invalid\n"
              "Invalid\n"
              "Invalid\n"
              "Invalid\n"
              "978-cn-001\t三体（典藏版）：地球往事—刘慈欣·著\t刘慈欣\t科幻|" +
                  biang +
                  "|硬科幻\t59.90\t3\n"
                  "978-cn-001\t三体（典藏版）：地球往事—刘慈欣·著\t刘慈欣\t科幻|" +
                  biang +
                  "|硬科幻\t59.90\t3\n"
                  "978-cn-001\t三体（典藏版）：地球往事—刘慈欣·著\t刘慈欣\t科幻|" +
                  biang +
                  "|硬科幻\t59.90\t3\n"
                  "119.80\n");

    // Verify Chinese records and 240-byte 60-code-point strings persist cleanly across restart.
    reset_runtime();

    const std::string run2_out = run_cli("su root sjtu\n"
                                         "show\n");

    EXPECT_EQ(run2_out,
              "978-cn-001\t三体（典藏版）：地球往事—刘慈欣·著\t刘慈欣\t科幻|" + biang +
                  "|硬科幻\t59.90\t1\n"
                  "978-cn-002\t" +
                  max_60_han + "\t加西亚·马尔克斯\t拉美文学\t40.00\t0\n");
}
