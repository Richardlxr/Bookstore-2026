
#include "bookstore/book_manager.h"
#include "bookstore/log_manager.h"
#include "bookstore/session_context.h"
#include "bookstore/types.h"
#include "error/error.h"

#include <cstdint>
#include <filesystem>
#include <gtest/gtest.h>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>

namespace fs = std::filesystem;

using namespace bookstore;

/**
 * @brief Unit test fixture for bookstore::BookManager
 *
 * Provides isolated persistent databases, session context,
 * log manager and helpers for verifying book operations.
 *
 * All input arguments are assumed to have been validated
 * by the parser.
 */
class BookManagerTest : public ::testing::Test {
protected:
    fs::path test_dir_;

    std::string book_db_path_;
    std::string name_index_path_;
    std::string author_index_path_;
    std::string keyword_index_path_;

    std::string finance_db_path_;
    std::string operation_db_path_;

    std::unique_ptr<SessionContext> session_context_;
    std::unique_ptr<LogManager> log_manager_;
    std::unique_ptr<BookManager> book_manager_;

    /**
     * @brief Recreate runtime components while preserving disk data.
     */
    void reset_runtime() {
        book_manager_.reset();
        log_manager_.reset();
        session_context_.reset();

        session_context_ = std::make_unique<SessionContext>();

        log_manager_ =
            std::make_unique<LogManager>(finance_db_path_, operation_db_path_, *session_context_);

        book_manager_ = std::make_unique<BookManager>(book_db_path_,
                                                      name_index_path_,
                                                      author_index_path_,
                                                      keyword_index_path_,
                                                      *session_context_,
                                                      *log_manager_);
    }

    void SetUp() override {
        test_dir_ = fs::temp_directory_path() / "bookstore_book_manager_test" /
                    ::testing::UnitTest::GetInstance()->current_test_info()->name();

        fs::remove_all(test_dir_);
        fs::create_directories(test_dir_);

        book_db_path_ = (test_dir_ / "books").string();
        name_index_path_ = (test_dir_ / "name_index").string();
        author_index_path_ = (test_dir_ / "author_index").string();
        keyword_index_path_ = (test_dir_ / "keyword_index").string();

        finance_db_path_ = (test_dir_ / "finance").string();
        operation_db_path_ = (test_dir_ / "operation").string();

        reset_runtime();
    }

    void TearDown() override {
        book_manager_.reset();
        log_manager_.reset();
        session_context_.reset();

        fs::remove_all(test_dir_);
    }

    /**
     * @brief Capture stdout and restore it even if an exception occurs.
     */
    template <typename Func> std::string capture_output(Func&& func) {
        std::ostringstream output;
        auto* old_buffer = std::cout.rdbuf(output.rdbuf());

        try {
            func();
        } catch (...) {
            std::cout.rdbuf(old_buffer);
            throw;
        }

        std::cout.rdbuf(old_buffer);
        return output.str();
    }

    void login_employee() { session_context_->log_in(UserId("employee"), Privilege::EMPLOYEE); }

    void login_customer() { session_context_->log_in(UserId("customer"), Privilege::CUSTOMER); }

    void login_admin() { session_context_->log_in(UserId("root"), Privilege::ADMIN); }

    /**
     * @brief Create a book and initialize its properties and stock.
     *
     * Monetary values are represented in cents.
     */
    void create_book(std::string_view isbn,
                     std::string_view name = "Book",
                     std::string_view author = "Author",
                     std::string_view keywords = "keyword",
                     Money price = 1000,
                     std::uint64_t stock = 0) {

        book_manager_->select_book(Isbn(isbn));

        book_manager_->modify(
            std::nullopt, BookName(name), Author(author), Keywords(keywords), price);

        if (stock > 0) {
            book_manager_->import(stock, Money{100});
        }
    }

    /**
     * @brief Query books and capture their exact output.
     */
    std::string show(const std::optional<Isbn>& isbn = std::nullopt,
                     const std::optional<BookName>& name = std::nullopt,
                     const std::optional<Author>& author = std::nullopt,
                     const std::optional<Keyword>& keyword = std::nullopt) {

        return capture_output([&] { book_manager_->show_book(isbn, name, author, keyword); });
    }

    std::string show_all() { return show(); }

    std::string show_by_isbn(std::string_view isbn) { return show(Isbn(isbn)); }

    std::string show_by_name(std::string_view name) { return show(std::nullopt, BookName(name)); }

    std::string show_by_author(std::string_view author) {
        return show(std::nullopt, std::nullopt, Author(author));
    }

    std::string show_by_keyword(std::string_view keyword) {
        return show(std::nullopt, std::nullopt, std::nullopt, Keyword(keyword));
    }

    /**
     * @brief Buy books and capture the total price output.
     */
    std::string buy(std::string_view isbn, std::uint64_t quantity) {
        return capture_output([&] { book_manager_->buy_book(Isbn(isbn), quantity); });
    }
};

// ============================================================
// Permission checks
// ============================================================

TEST_F(BookManagerTest, GuestPermissionDenied) {
    EXPECT_THROW(book_manager_->select_book(Isbn("001")), BookStoreError);

    EXPECT_THROW(book_manager_->modify(
                     std::nullopt, BookName("NewName"), std::nullopt, std::nullopt, std::nullopt),
                 BookStoreError);

    EXPECT_THROW(book_manager_->import(1, Money{100}), BookStoreError);

    EXPECT_THROW(buy("001", 1), BookStoreError);

    EXPECT_THROW(show_all(), BookStoreError);
}

TEST_F(BookManagerTest, CustomerPermissionRestrictions) {
    login_employee();

    create_book("001", "Book", "Author", "key", 1000, 10);

    session_context_->pop_session();

    login_customer();

    EXPECT_THROW(book_manager_->select_book(Isbn("001")), BookStoreError);

    // Set selection directly to isolate permission checks
    // from the selected-book precondition.
    session_context_->select_book(Isbn("001"));

    EXPECT_THROW(book_manager_->modify(
                     std::nullopt, BookName("NewName"), std::nullopt, std::nullopt, std::nullopt),
                 BookStoreError);

    EXPECT_THROW(book_manager_->import(1, Money{100}), BookStoreError);

    EXPECT_EQ(show_by_isbn("001"), "001\tBook\tAuthor\tkey\t10.00\t10\n");

    EXPECT_EQ(buy("001", 1), "10.00\n");

    EXPECT_EQ(show_by_isbn("001"), "001\tBook\tAuthor\tkey\t10.00\t9\n");
}

TEST_F(BookManagerTest, AdminPermissionAllowed) {
    login_admin();

    EXPECT_NO_THROW(book_manager_->select_book(Isbn("001")));

    EXPECT_NO_THROW(book_manager_->modify(
        std::nullopt, BookName("Book"), std::nullopt, std::nullopt, Money{1000}));

    EXPECT_NO_THROW(book_manager_->import(10, Money{100}));

    EXPECT_EQ(show_by_isbn("001"), "001\tBook\t\t\t10.00\t10\n");

    EXPECT_EQ(buy("001", 1), "10.00\n");
}

// ============================================================
// select_book
// ============================================================

TEST_F(BookManagerTest, SelectCreatesMissingBook) {
    login_employee();

    EXPECT_EQ(capture_output([&] { book_manager_->select_book(Isbn("001")); }), "");

    EXPECT_EQ(session_context_->curr_isbn(), Isbn("001"));

    EXPECT_EQ(show_by_isbn("001"), "001\t\t\t\t0.00\t0\n");

    EXPECT_EQ(show_all(), "001\t\t\t\t0.00\t0\n");
}

TEST_F(BookManagerTest, SelectExistingBookPreservesData) {
    login_employee();

    create_book("001", "Book", "Author", "a|b", 1250, 10);

    book_manager_->select_book(Isbn("001"));
    book_manager_->select_book(Isbn("001"));

    EXPECT_EQ(session_context_->curr_isbn(), Isbn("001"));

    EXPECT_EQ(show_all(), "001\tBook\tAuthor\ta|b\t12.50\t10\n");
}

TEST_F(BookManagerTest, SelectOverridesCurrentSelection) {
    login_employee();

    book_manager_->select_book(Isbn("001"));
    EXPECT_EQ(session_context_->curr_isbn(), Isbn("001"));

    book_manager_->select_book(Isbn("002"));
    EXPECT_EQ(session_context_->curr_isbn(), Isbn("002"));

    book_manager_->select_book(Isbn("001"));
    EXPECT_EQ(session_context_->curr_isbn(), Isbn("001"));

    EXPECT_EQ(show_all(),
              "001\t\t\t\t0.00\t0\n"
              "002\t\t\t\t0.00\t0\n");
}

TEST_F(BookManagerTest, SelectionIsSessionLocal) {
    login_admin();

    book_manager_->select_book(Isbn("001"));

    login_employee();

    book_manager_->select_book(Isbn("002"));

    EXPECT_EQ(session_context_->curr_isbn(), Isbn("002"));

    session_context_->pop_session();

    EXPECT_EQ(session_context_->curr_isbn(), Isbn("001"));

    session_context_->pop_session();

    EXPECT_FALSE(session_context_->curr_isbn().has_value());

    login_employee();

    EXPECT_FALSE(session_context_->curr_isbn().has_value());
}

TEST_F(BookManagerTest, SelectedBookPersistsAcrossRestart) {
    login_employee();

    book_manager_->select_book(Isbn("001"));

    reset_runtime();

    EXPECT_FALSE(session_context_->curr_isbn().has_value());

    login_employee();

    EXPECT_FALSE(session_context_->curr_isbn().has_value());

    EXPECT_EQ(show_by_isbn("001"), "001\t\t\t\t0.00\t0\n");
}

// ============================================================
// modify: basic behavior
// ============================================================

TEST_F(BookManagerTest, ModifyRequiresSelectedBook) {
    login_employee();

    EXPECT_THROW(book_manager_->modify(
                     std::nullopt, BookName("NewName"), std::nullopt, std::nullopt, std::nullopt),
                 BookStoreError);

    EXPECT_EQ(show_all(), "\n");
}

TEST_F(BookManagerTest, ModifySingleFieldPreservesOtherFields) {
    login_employee();

    create_book("001", "Old", "Author", "a|b", 1000, 10);

    book_manager_->modify(std::nullopt, BookName("New"), std::nullopt, std::nullopt, std::nullopt);

    EXPECT_EQ(show_by_isbn("001"), "001\tNew\tAuthor\ta|b\t10.00\t10\n");

    book_manager_->modify(
        std::nullopt, std::nullopt, Author("NewAuthor"), std::nullopt, std::nullopt);

    EXPECT_EQ(show_by_isbn("001"), "001\tNew\tNewAuthor\ta|b\t10.00\t10\n");

    book_manager_->modify(std::nullopt, std::nullopt, std::nullopt, Keywords("c|d"), std::nullopt);

    EXPECT_EQ(show_by_isbn("001"), "001\tNew\tNewAuthor\tc|d\t10.00\t10\n");

    book_manager_->modify(std::nullopt, std::nullopt, std::nullopt, std::nullopt, Money{2550});

    EXPECT_EQ(show_by_isbn("001"), "001\tNew\tNewAuthor\tc|d\t25.50\t10\n");
}

TEST_F(BookManagerTest, ModifyAllFields) {
    login_employee();

    create_book("001", "Old", "OldAuthor", "old", 1000, 10);

    EXPECT_EQ(
        capture_output([&] {
            book_manager_->modify(
                Isbn("002"), BookName("New"), Author("NewAuthor"), Keywords("z|a|m"), Money{2550});
        }),
        "");

    EXPECT_EQ(show_by_isbn("001"), "\n");

    EXPECT_EQ(show_by_isbn("002"), "002\tNew\tNewAuthor\tz|a|m\t25.50\t10\n");

    EXPECT_EQ(session_context_->curr_isbn(), Isbn("002"));
}

TEST_F(BookManagerTest, ModifyRejectsSameIsbn) {
    login_employee();

    create_book("001");

    const auto before = show_by_isbn("001");

    EXPECT_THROW(
        book_manager_->modify(Isbn("001"), std::nullopt, std::nullopt, std::nullopt, std::nullopt),
        BookStoreError);

    EXPECT_EQ(show_by_isbn("001"), before);

    EXPECT_EQ(session_context_->curr_isbn(), Isbn("001"));
}

TEST_F(BookManagerTest, ModifyRejectsDuplicateIsbn) {
    login_employee();

    create_book("001");
    create_book("002");

    book_manager_->select_book(Isbn("001"));

    const auto before = show_all();

    EXPECT_THROW(
        book_manager_->modify(Isbn("002"), std::nullopt, std::nullopt, std::nullopt, std::nullopt),
        BookStoreError);

    EXPECT_EQ(show_all(), before);

    EXPECT_EQ(session_context_->curr_isbn(), Isbn("001"));
}

TEST_F(BookManagerTest, ModifyPreservesKeywordOrder) {
    login_employee();

    create_book("001", "Book", "Author", "z|a|m");

    EXPECT_EQ(show_by_isbn("001"), "001\tBook\tAuthor\tz|a|m\t10.00\t0\n");

    book_manager_->modify(
        std::nullopt, std::nullopt, std::nullopt, Keywords("m|z|a"), std::nullopt);

    const std::string expected = "001\tBook\tAuthor\tm|z|a\t10.00\t0\n";

    EXPECT_EQ(show_by_isbn("001"), expected);
    EXPECT_EQ(show_by_keyword("m"), expected);
    EXPECT_EQ(show_by_keyword("z"), expected);
    EXPECT_EQ(show_by_keyword("a"), expected);
}

TEST_F(BookManagerTest, ModifySameNonIsbnValuesIsAllowed) {
    login_employee();

    create_book("001", "Book", "Author", "a|b", 1000, 10);

    const std::string expected = "001\tBook\tAuthor\ta|b\t10.00\t10\n";

    for (int i = 0; i < 3; ++i) {
        EXPECT_NO_THROW(book_manager_->modify(
            std::nullopt, BookName("Book"), Author("Author"), Keywords("a|b"), Money{1000}));
    }

    // Repeated modifications must not duplicate index entries.
    EXPECT_EQ(show_all(), expected);
    EXPECT_EQ(show_by_isbn("001"), expected);
    EXPECT_EQ(show_by_name("Book"), expected);
    EXPECT_EQ(show_by_author("Author"), expected);
    EXPECT_EQ(show_by_keyword("a"), expected);
    EXPECT_EQ(show_by_keyword("b"), expected);
}

// ============================================================
// modify: atomicity
// ============================================================

TEST_F(BookManagerTest, ModifyDuplicateIsbnIsAtomic) {
    login_employee();

    create_book("001", "OldName", "OldAuthor", "old|shared", 1000, 10);

    create_book("002", "Other", "OtherAuthor", "shared", 2000, 5);

    book_manager_->select_book(Isbn("001"));

    const std::string first = "001\tOldName\tOldAuthor\told|shared\t10.00\t10\n";

    const std::string second = "002\tOther\tOtherAuthor\tshared\t20.00\t5\n";

    // All arguments are syntactically valid, but the new
    // ISBN conflicts with another existing book.
    EXPECT_EQ(capture_output([&] {
                  EXPECT_THROW(book_manager_->modify(Isbn("002"),
                                                     BookName("NewName"),
                                                     Author("NewAuthor"),
                                                     Keywords("new"),
                                                     Money{9999}),
                               BookStoreError);
              }),
              "");

    // Verify primary database.
    EXPECT_EQ(show_all(), first + second);
    EXPECT_EQ(show_by_isbn("001"), first);
    EXPECT_EQ(show_by_isbn("002"), second);

    // Verify old index entries.
    EXPECT_EQ(show_by_name("OldName"), first);
    EXPECT_EQ(show_by_author("OldAuthor"), first);
    EXPECT_EQ(show_by_keyword("old"), first);
    EXPECT_EQ(show_by_keyword("shared"), first + second);

    // Verify that no new index entries were inserted.
    EXPECT_EQ(show_by_name("NewName"), "\n");
    EXPECT_EQ(show_by_author("NewAuthor"), "\n");
    EXPECT_EQ(show_by_keyword("new"), "\n");

    // Verify current selection.
    EXPECT_EQ(session_context_->curr_isbn(), Isbn("001"));
}

TEST_F(BookManagerTest, ModifySameIsbnIsAtomic) {
    login_employee();

    create_book("001", "Book", "Author", "key", 1000, 10);

    const std::string expected = "001\tBook\tAuthor\tkey\t10.00\t10\n";

    EXPECT_THROW(
        book_manager_->modify(
            Isbn("001"), BookName("NewName"), Author("NewAuthor"), Keywords("new"), Money{5000}),
        BookStoreError);

    EXPECT_EQ(show_all(), expected);
    EXPECT_EQ(show_by_isbn("001"), expected);

    EXPECT_EQ(show_by_name("Book"), expected);
    EXPECT_EQ(show_by_author("Author"), expected);
    EXPECT_EQ(show_by_keyword("key"), expected);

    EXPECT_EQ(show_by_name("NewName"), "\n");
    EXPECT_EQ(show_by_author("NewAuthor"), "\n");
    EXPECT_EQ(show_by_keyword("new"), "\n");

    EXPECT_EQ(session_context_->curr_isbn(), Isbn("001"));
}

// ============================================================
// modify: secondary index synchronization
// ============================================================

TEST_F(BookManagerTest, ModifyNameAndAuthorUpdatesIndexes) {
    login_employee();

    create_book("001", "OldName", "OldAuthor", "key");

    book_manager_->modify(
        std::nullopt, BookName("NewName"), Author("NewAuthor"), std::nullopt, std::nullopt);

    const std::string expected = "001\tNewName\tNewAuthor\tkey\t10.00\t0\n";

    EXPECT_EQ(show_by_name("OldName"), "\n");
    EXPECT_EQ(show_by_name("NewName"), expected);

    EXPECT_EQ(show_by_author("OldAuthor"), "\n");
    EXPECT_EQ(show_by_author("NewAuthor"), expected);

    // Unchanged keyword index must remain valid.
    EXPECT_EQ(show_by_keyword("key"), expected);
}

TEST_F(BookManagerTest, ModifyKeywordsUpdatesIndexes) {
    login_employee();

    create_book("001", "Book", "Author", "a|b|c");

    book_manager_->modify(
        std::nullopt, std::nullopt, std::nullopt, Keywords("d|b|e"), std::nullopt);

    const std::string expected = "001\tBook\tAuthor\td|b|e\t10.00\t0\n";

    // Removed keywords.
    EXPECT_EQ(show_by_keyword("a"), "\n");
    EXPECT_EQ(show_by_keyword("c"), "\n");

    // Newly inserted keywords.
    EXPECT_EQ(show_by_keyword("d"), expected);
    EXPECT_EQ(show_by_keyword("e"), expected);

    // Retained keyword must appear exactly once.
    EXPECT_EQ(show_by_keyword("b"), expected);

    EXPECT_EQ(show_by_name("Book"), expected);
    EXPECT_EQ(show_by_author("Author"), expected);
}

TEST_F(BookManagerTest, ModifyPreservesOtherBooksSharedIndexes) {
    login_employee();

    create_book("001", "Shared", "Author", "shared|a");
    create_book("002", "Shared", "Author", "shared|b");

    const std::string old_first = "001\tShared\tAuthor\tshared|a\t10.00\t0\n";

    const std::string second = "002\tShared\tAuthor\tshared|b\t10.00\t0\n";

    ASSERT_EQ(show_by_name("Shared"), old_first + second);
    ASSERT_EQ(show_by_author("Author"), old_first + second);
    ASSERT_EQ(show_by_keyword("shared"), old_first + second);

    book_manager_->select_book(Isbn("001"));

    book_manager_->modify(
        std::nullopt, BookName("New"), Author("NewAuthor"), Keywords("new"), std::nullopt);

    const std::string first = "001\tNew\tNewAuthor\tnew\t10.00\t0\n";

    // Removing one book's index entries must not remove
    // entries belonging to another book with the same key.
    EXPECT_EQ(show_by_name("Shared"), second);
    EXPECT_EQ(show_by_name("New"), first);

    EXPECT_EQ(show_by_author("Author"), second);
    EXPECT_EQ(show_by_author("NewAuthor"), first);

    EXPECT_EQ(show_by_keyword("shared"), second);
    EXPECT_EQ(show_by_keyword("a"), "\n");
    EXPECT_EQ(show_by_keyword("b"), second);
    EXPECT_EQ(show_by_keyword("new"), first);

    EXPECT_EQ(show_all(), first + second);
}

TEST_F(BookManagerTest, ModifyIsbnMigratesAllIndexes) {
    login_employee();

    create_book("001", "Book", "Author", "a|b", 1250, 10);

    book_manager_->modify(Isbn("003"), std::nullopt, std::nullopt, std::nullopt, std::nullopt);

    const std::string expected = "003\tBook\tAuthor\ta|b\t12.50\t10\n";

    EXPECT_EQ(show_all(), expected);
    EXPECT_EQ(show_by_isbn("001"), "\n");
    EXPECT_EQ(show_by_isbn("003"), expected);

    EXPECT_EQ(show_by_name("Book"), expected);
    EXPECT_EQ(show_by_author("Author"), expected);
    EXPECT_EQ(show_by_keyword("a"), expected);
    EXPECT_EQ(show_by_keyword("b"), expected);

    EXPECT_EQ(session_context_->curr_isbn(), Isbn("003"));
}

TEST_F(BookManagerTest, ModifyIsbnAndFieldsMigratesIndexes) {
    login_employee();

    create_book("001", "OldName", "OldAuthor", "old|shared");

    book_manager_->modify(
        Isbn("002"), BookName("NewName"), Author("NewAuthor"), Keywords("new|shared"), Money{2000});

    const std::string expected = "002\tNewName\tNewAuthor\tnew|shared\t20.00\t0\n";

    EXPECT_EQ(show_all(), expected);

    EXPECT_EQ(show_by_isbn("001"), "\n");
    EXPECT_EQ(show_by_isbn("002"), expected);

    EXPECT_EQ(show_by_name("OldName"), "\n");
    EXPECT_EQ(show_by_name("NewName"), expected);

    EXPECT_EQ(show_by_author("OldAuthor"), "\n");
    EXPECT_EQ(show_by_author("NewAuthor"), expected);

    EXPECT_EQ(show_by_keyword("old"), "\n");
    EXPECT_EQ(show_by_keyword("new"), expected);
    EXPECT_EQ(show_by_keyword("shared"), expected);

    EXPECT_EQ(session_context_->curr_isbn(), Isbn("002"));
}

TEST_F(BookManagerTest, ModifyIsbnPreservesSharedIndexes) {
    login_employee();

    create_book("001", "Shared", "Author", "key");
    create_book("002", "Shared", "Author", "key");

    book_manager_->select_book(Isbn("001"));

    book_manager_->modify(Isbn("003"), std::nullopt, std::nullopt, std::nullopt, std::nullopt);

    const std::string expected = "002\tShared\tAuthor\tkey\t10.00\t0\n"
                                 "003\tShared\tAuthor\tkey\t10.00\t0\n";

    EXPECT_EQ(show_by_isbn("001"), "\n");

    EXPECT_EQ(show_all(), expected);
    EXPECT_EQ(show_by_name("Shared"), expected);
    EXPECT_EQ(show_by_author("Author"), expected);
    EXPECT_EQ(show_by_keyword("key"), expected);
}

TEST_F(BookManagerTest, ModifyPricePreservesIndexes) {
    login_employee();

    create_book("001", "Book", "Author", "a|b");

    book_manager_->modify(std::nullopt, std::nullopt, std::nullopt, std::nullopt, Money{2500});

    const std::string expected = "001\tBook\tAuthor\ta|b\t25.00\t0\n";

    EXPECT_EQ(show_by_isbn("001"), expected);
    EXPECT_EQ(show_by_name("Book"), expected);
    EXPECT_EQ(show_by_author("Author"), expected);
    EXPECT_EQ(show_by_keyword("a"), expected);
    EXPECT_EQ(show_by_keyword("b"), expected);
}

// ============================================================
// modify: nested session synchronization
// ============================================================

TEST_F(BookManagerTest, ModifyIsbnUpdatesAllMatchingSessions) {
    // Frame 1: no selected book.
    login_admin();

    ASSERT_FALSE(session_context_->curr_isbn().has_value());

    // Frame 2: selects the original book.
    login_employee();
    create_book("001");

    // Frame 3: selects a different book.
    login_employee();
    create_book("999");

    // Frame 4: selects the original book.
    login_employee();
    book_manager_->select_book(Isbn("001"));

    // Frame 5: also selects the original book.
    login_employee();
    book_manager_->select_book(Isbn("001"));

    book_manager_->modify(Isbn("002"), std::nullopt, std::nullopt, std::nullopt, std::nullopt);

    // Frame 5: updated.
    EXPECT_EQ(session_context_->curr_isbn(), Isbn("002"));

    session_context_->pop_session();

    // Frame 4: updated.
    EXPECT_EQ(session_context_->curr_isbn(), Isbn("002"));

    session_context_->pop_session();

    // Frame 3: unchanged.
    EXPECT_EQ(session_context_->curr_isbn(), Isbn("999"));

    session_context_->pop_session();

    // Frame 2: updated.
    EXPECT_EQ(session_context_->curr_isbn(), Isbn("002"));

    session_context_->pop_session();

    // Frame 1: still unselected.
    EXPECT_FALSE(session_context_->curr_isbn().has_value());
}

TEST_F(BookManagerTest, FailedModifyPreservesAllSessionSelections) {
    login_admin();

    create_book("001");
    create_book("002");

    book_manager_->select_book(Isbn("001"));

    login_employee();

    book_manager_->select_book(Isbn("001"));

    EXPECT_THROW(book_manager_->modify(
                     Isbn("002"), BookName("NewName"), std::nullopt, std::nullopt, Money{2000}),
                 BookStoreError);

    EXPECT_EQ(session_context_->curr_isbn(), Isbn("001"));

    session_context_->pop_session();

    EXPECT_EQ(session_context_->curr_isbn(), Isbn("001"));
}

// ============================================================
// import
// ============================================================

TEST_F(BookManagerTest, ImportRequiresSelectedBook) {
    login_employee();

    EXPECT_THROW(book_manager_->import(10, Money{1000}), BookStoreError);

    EXPECT_EQ(show_all(), "\n");
}

TEST_F(BookManagerTest, ImportIncreasesStockWithoutChangingPrice) {
    login_employee();

    create_book("001", "Book", "Author", "key", 1250);

    EXPECT_EQ(capture_output([&] { book_manager_->import(10, Money{5000}); }), "");

    EXPECT_EQ(show_by_isbn("001"), "001\tBook\tAuthor\tkey\t12.50\t10\n");

    EXPECT_EQ(capture_output([&] { book_manager_->import(5, Money{3000}); }), "");

    const std::string expected = "001\tBook\tAuthor\tkey\t12.50\t15\n";

    EXPECT_EQ(show_by_isbn("001"), expected);

    // Import must not damage secondary indexes.
    EXPECT_EQ(show_by_name("Book"), expected);
    EXPECT_EQ(show_by_author("Author"), expected);
    EXPECT_EQ(show_by_keyword("key"), expected);

    EXPECT_EQ(session_context_->curr_isbn(), Isbn("001"));
}

TEST_F(BookManagerTest, ImportOnlyChangesSelectedBook) {
    login_employee();

    create_book("001", "First", "Author", "key", 1000, 5);
    create_book("002", "Second", "Author", "key", 2000, 10);

    book_manager_->select_book(Isbn("001"));

    book_manager_->import(3, Money{100});

    EXPECT_EQ(show_by_isbn("001"), "001\tFirst\tAuthor\tkey\t10.00\t8\n");

    EXPECT_EQ(show_by_isbn("002"), "002\tSecond\tAuthor\tkey\t20.00\t10\n");
}

TEST_F(BookManagerTest, ImportNewlySelectedBook) {
    login_employee();

    book_manager_->select_book(Isbn("001"));

    EXPECT_EQ(capture_output([&] { book_manager_->import(10, Money{1000}); }), "");

    EXPECT_EQ(show_by_isbn("001"), "001\t\t\t\t0.00\t10\n");
}

// ============================================================
// buy_book
// ============================================================

TEST_F(BookManagerTest, BuyDeductsStockAndPrintsTotalPrice) {
    login_employee();

    create_book("001", "Book", "Author", "key", 1250, 10);

    session_context_->pop_session();

    login_customer();

    // Customers can buy without selecting a book.
    ASSERT_FALSE(session_context_->curr_isbn().has_value());

    EXPECT_EQ(buy("001", 3), "37.50\n");

    const std::string expected = "001\tBook\tAuthor\tkey\t12.50\t7\n";

    EXPECT_EQ(show_by_isbn("001"), expected);
    EXPECT_EQ(show_by_name("Book"), expected);
    EXPECT_EQ(show_by_author("Author"), expected);
    EXPECT_EQ(show_by_keyword("key"), expected);

    EXPECT_FALSE(session_context_->curr_isbn().has_value());
}

TEST_F(BookManagerTest, BuyEntireStockIsAllowed) {
    login_employee();

    create_book("001", "Book", "Author", "key", 1000, 5);

    EXPECT_EQ(buy("001", 5), "50.00\n");

    EXPECT_EQ(show_by_isbn("001"), "001\tBook\tAuthor\tkey\t10.00\t0\n");
}

TEST_F(BookManagerTest, BuyMissingBookFailsWithoutOutput) {
    login_customer();

    EXPECT_EQ(capture_output([&] {
                  EXPECT_THROW(book_manager_->buy_book(Isbn("missing"), 1), BookStoreError);
              }),
              "");

    EXPECT_EQ(show_by_isbn("missing"), "\n");
    EXPECT_EQ(show_all(), "\n");
}

TEST_F(BookManagerTest, BuyInsufficientStockFailsWithoutSideEffects) {
    login_employee();

    create_book("001", "Book", "Author", "key", 1000, 5);

    const std::string expected = "001\tBook\tAuthor\tkey\t10.00\t5\n";

    EXPECT_EQ(capture_output(
                  [&] { EXPECT_THROW(book_manager_->buy_book(Isbn("001"), 6), BookStoreError); }),
              "");

    EXPECT_EQ(show_all(), expected);
    EXPECT_EQ(show_by_isbn("001"), expected);

    EXPECT_EQ(show_by_name("Book"), expected);
    EXPECT_EQ(show_by_author("Author"), expected);
    EXPECT_EQ(show_by_keyword("key"), expected);

    EXPECT_EQ(session_context_->curr_isbn(), Isbn("001"));
}

TEST_F(BookManagerTest, BuyFromEmptyStockFails) {
    login_employee();

    create_book("001", "Book", "Author", "key", 1000, 0);

    EXPECT_EQ(capture_output(
                  [&] { EXPECT_THROW(book_manager_->buy_book(Isbn("001"), 1), BookStoreError); }),
              "");

    EXPECT_EQ(show_by_isbn("001"), "001\tBook\tAuthor\tkey\t10.00\t0\n");
}

TEST_F(BookManagerTest, BuyZeroPriceBookIsAllowed) {
    login_employee();

    create_book("001", "FreeBook", "Author", "key", 0, 5);

    EXPECT_EQ(buy("001", 2), "0.00\n");

    EXPECT_EQ(show_by_isbn("001"), "001\tFreeBook\tAuthor\tkey\t0.00\t3\n");
}

TEST_F(BookManagerTest, BuyLargeTotalPrice) {
    login_employee();

    // Total price in cents exceeds the 32-bit integer range.
    create_book("001", "Expensive", "Author", "key", Money{1000000000LL}, 10);

    EXPECT_EQ(buy("001", 5), "50000000.00\n");

    EXPECT_EQ(show_by_isbn("001"), "001\tExpensive\tAuthor\tkey\t10000000.00\t5\n");
}

TEST_F(BookManagerTest, BuyPreservesCurrentSelection) {
    login_employee();

    create_book("001", "First", "Author", "key", 1000, 5);
    create_book("002", "Second", "Author", "key", 2000, 5);

    ASSERT_EQ(session_context_->curr_isbn(), Isbn("002"));

    EXPECT_EQ(buy("001", 1), "10.00\n");

    EXPECT_EQ(session_context_->curr_isbn(), Isbn("002"));

    EXPECT_EQ(show_by_isbn("001"), "001\tFirst\tAuthor\tkey\t10.00\t4\n");

    EXPECT_EQ(show_by_isbn("002"), "002\tSecond\tAuthor\tkey\t20.00\t5\n");
}

TEST_F(BookManagerTest, BuyMultipleTimes) {
    login_employee();

    create_book("001", "Book", "Author", "key", 125, 10);

    EXPECT_EQ(buy("001", 3), "3.75\n");
    EXPECT_EQ(buy("001", 2), "2.50\n");
    EXPECT_EQ(buy("001", 5), "6.25\n");

    EXPECT_EQ(show_by_isbn("001"), "001\tBook\tAuthor\tkey\t1.25\t0\n");

    EXPECT_THROW(book_manager_->buy_book(Isbn("001"), 1), BookStoreError);
}

// ============================================================
// show_book
// ============================================================

TEST_F(BookManagerTest, ShowEmptyDatabase) {
    login_customer();

    EXPECT_EQ(show_all(), "\n");
}

TEST_F(BookManagerTest, ShowAllBooksSortedByIsbn) {
    login_employee();

    create_book("2", "Second", "Author", "key");
    create_book("10", "Tenth", "Author", "key");
    create_book("1", "First", "Author", "key");

    // ISBN ordering is lexicographical, not numerical.
    EXPECT_EQ(show_all(),
              "1\tFirst\tAuthor\tkey\t10.00\t0\n"
              "10\tTenth\tAuthor\tkey\t10.00\t0\n"
              "2\tSecond\tAuthor\tkey\t10.00\t0\n");
}

TEST_F(BookManagerTest, ShowByIsbnUsesExactMatch) {
    login_employee();

    create_book("001");
    create_book("0010");

    EXPECT_EQ(show_by_isbn("001"), "001\tBook\tAuthor\tkeyword\t10.00\t0\n");

    EXPECT_EQ(show_by_isbn("0010"), "0010\tBook\tAuthor\tkeyword\t10.00\t0\n");

    EXPECT_EQ(show_by_isbn("00"), "\n");
}

TEST_F(BookManagerTest, ShowBySecondaryIndexesSortedByIsbn) {
    login_employee();

    create_book("003", "Shared", "Author", "key|c");
    create_book("001", "Shared", "Author", "key|a");
    create_book("002", "Shared", "Author", "key|b");

    create_book("004", "Other", "OtherAuthor", "other");

    const std::string expected = "001\tShared\tAuthor\tkey|a\t10.00\t0\n"
                                 "002\tShared\tAuthor\tkey|b\t10.00\t0\n"
                                 "003\tShared\tAuthor\tkey|c\t10.00\t0\n";

    EXPECT_EQ(show_by_name("Shared"), expected);
    EXPECT_EQ(show_by_author("Author"), expected);
    EXPECT_EQ(show_by_keyword("key"), expected);
}

TEST_F(BookManagerTest, ShowSecondaryIndexesUseExactMatch) {
    login_employee();

    create_book("001", "BookName", "AuthorName", "cpp|programming");

    const std::string expected = "001\tBookName\tAuthorName\tcpp|programming\t10.00\t0\n";

    EXPECT_EQ(show_by_name("Book"), "\n");
    EXPECT_EQ(show_by_name("BookName"), expected);

    EXPECT_EQ(show_by_author("Author"), "\n");
    EXPECT_EQ(show_by_author("AuthorName"), expected);

    EXPECT_EQ(show_by_keyword("cp"), "\n");
    EXPECT_EQ(show_by_keyword("cpp"), expected);
    EXPECT_EQ(show_by_keyword("programming"), expected);
}

TEST_F(BookManagerTest, ShowNoMatchingResultPrintsOneNewline) {
    login_employee();

    create_book("001");

    EXPECT_EQ(show_by_isbn("missing"), "\n");
    EXPECT_EQ(show_by_name("missing"), "\n");
    EXPECT_EQ(show_by_author("missing"), "\n");
    EXPECT_EQ(show_by_keyword("missing"), "\n");
}

TEST_F(BookManagerTest, ShowFormatsMoneyWithTwoDecimalPlaces) {
    login_employee();

    create_book("001", "Book", "Author", "key", 0);
    create_book("002", "Book", "Author", "key", 1);
    create_book("003", "Book", "Author", "key", 10);
    create_book("004", "Book", "Author", "key", 100);
    create_book("005", "Book", "Author", "key", 12345);

    EXPECT_EQ(show_all(),
              "001\tBook\tAuthor\tkey\t0.00\t0\n"
              "002\tBook\tAuthor\tkey\t0.01\t0\n"
              "003\tBook\tAuthor\tkey\t0.10\t0\n"
              "004\tBook\tAuthor\tkey\t1.00\t0\n"
              "005\tBook\tAuthor\tkey\t123.45\t0\n");
}

TEST_F(BookManagerTest, ShowPreservesEmptyFields) {
    login_employee();

    book_manager_->select_book(Isbn("001"));
    book_manager_->select_book(Isbn("002"));

    book_manager_->modify(std::nullopt, BookName("Book"), std::nullopt, std::nullopt, std::nullopt);

    book_manager_->select_book(Isbn("003"));

    book_manager_->modify(std::nullopt, std::nullopt, Author("Author"), std::nullopt, std::nullopt);

    EXPECT_EQ(show_all(),
              "001\t\t\t\t0.00\t0\n"
              "002\tBook\t\t\t0.00\t0\n"
              "003\t\tAuthor\t\t0.00\t0\n");
}

TEST_F(BookManagerTest, ShowDoesNotChangeCurrentSelection) {
    login_employee();

    create_book("001");
    create_book("002");

    ASSERT_EQ(session_context_->curr_isbn(), Isbn("002"));

    show_all();
    show_by_isbn("001");
    show_by_name("Book");
    show_by_author("Author");
    show_by_keyword("keyword");
    show_by_isbn("missing");

    EXPECT_EQ(session_context_->curr_isbn(), Isbn("002"));
}

// ============================================================
// Persistence
// ============================================================

TEST_F(BookManagerTest, BookAndIndexesPersistAcrossRestart) {
    login_employee();

    create_book("001", "Old", "OldAuthor", "old", 1250, 10);

    book_manager_->modify(
        Isbn("002"), BookName("New"), Author("NewAuthor"), Keywords("b|a"), std::nullopt);

    book_manager_->import(5, Money{1000});

    EXPECT_EQ(buy("002", 3), "37.50\n");

    reset_runtime();

    // Sessions must not persist across restarts.
    EXPECT_EQ(session_context_->curr_privilege(), Privilege::GUEST);

    EXPECT_FALSE(session_context_->curr_isbn().has_value());

    login_employee();

    EXPECT_FALSE(session_context_->curr_isbn().has_value());

    const std::string expected = "002\tNew\tNewAuthor\tb|a\t12.50\t12\n";

    // Verify persisted primary database.
    EXPECT_EQ(show_all(), expected);
    EXPECT_EQ(show_by_isbn("001"), "\n");
    EXPECT_EQ(show_by_isbn("002"), expected);

    // Verify persisted name index.
    EXPECT_EQ(show_by_name("Old"), "\n");
    EXPECT_EQ(show_by_name("New"), expected);

    // Verify persisted author index.
    EXPECT_EQ(show_by_author("OldAuthor"), "\n");
    EXPECT_EQ(show_by_author("NewAuthor"), expected);

    // Verify persisted keyword index.
    EXPECT_EQ(show_by_keyword("old"), "\n");
    EXPECT_EQ(show_by_keyword("a"), expected);
    EXPECT_EQ(show_by_keyword("b"), expected);

    // Existing persisted books must remain editable.
    book_manager_->select_book(Isbn("002"));

    EXPECT_EQ(session_context_->curr_isbn(), Isbn("002"));

    book_manager_->import(3, Money{100});

    EXPECT_EQ(show_by_isbn("002"), "002\tNew\tNewAuthor\tb|a\t12.50\t15\n");
}

TEST_F(BookManagerTest, FailedModifyRemainsAtomicAcrossRestart) {
    login_employee();

    create_book("001", "First", "Author", "a", 1000, 10);
    create_book("002", "Second", "Author", "b", 2000, 5);

    book_manager_->select_book(Isbn("001"));

    EXPECT_THROW(
        book_manager_->modify(
            Isbn("002"), BookName("New"), Author("NewAuthor"), Keywords("new"), Money{9999}),
        BookStoreError);

    reset_runtime();

    login_employee();

    const std::string first = "001\tFirst\tAuthor\ta\t10.00\t10\n";

    const std::string second = "002\tSecond\tAuthor\tb\t20.00\t5\n";

    EXPECT_EQ(show_all(), first + second);

    EXPECT_EQ(show_by_name("First"), first);
    EXPECT_EQ(show_by_name("Second"), second);
    EXPECT_EQ(show_by_author("Author"), first + second);
    EXPECT_EQ(show_by_keyword("a"), first);
    EXPECT_EQ(show_by_keyword("b"), second);

    EXPECT_EQ(show_by_name("New"), "\n");
    EXPECT_EQ(show_by_author("NewAuthor"), "\n");
    EXPECT_EQ(show_by_keyword("new"), "\n");
}
