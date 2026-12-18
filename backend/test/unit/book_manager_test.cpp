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
#include <vector>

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
    using BookList = std::vector<BookInfo>;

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

    static BookInfo make_book(std::string_view isbn,
                              std::string_view name = "",
                              std::string_view author = "",
                              std::string_view keywords = "",
                              Money price = 0,
                              std::uint64_t stock = 0) {
        BookInfo info{};
        info.isbn = Isbn(isbn);
        info.name = BookName(name);
        info.author = Author(author);
        info.keywords = Keywords(keywords);
        info.price = price;
        info.stock = stock;
        return info;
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
     * @brief Query books and return matching structured BookInfo records.
     */
    BookList show(const std::optional<Isbn>& isbn = std::nullopt,
                  const std::optional<BookName>& name = std::nullopt,
                  const std::optional<Author>& author = std::nullopt,
                  const std::optional<Keyword>& keyword = std::nullopt) {

        return book_manager_->show_book(isbn, name, author, keyword);
    }

    BookList show_all() { return show(); }

    BookList show_by_isbn(std::string_view isbn) { return show(Isbn(isbn)); }

    BookList show_by_name(std::string_view name) { return show(std::nullopt, BookName(name)); }

    BookList show_by_author(std::string_view author) {
        return show(std::nullopt, std::nullopt, Author(author));
    }

    BookList show_by_keyword(std::string_view keyword) {
        return show(std::nullopt, std::nullopt, std::nullopt, Keyword(keyword));
    }

    /**
     * @brief Buy books and return the total price in cents.
     */
    Money buy(std::string_view isbn, std::uint64_t quantity) {
        return book_manager_->buy_book(Isbn(isbn), quantity);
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

    EXPECT_EQ(show_by_isbn("001"), (BookList{make_book("001", "Book", "Author", "key", 1000, 10)}));

    EXPECT_EQ(buy("001", 1), Money{1000});

    EXPECT_EQ(show_by_isbn("001"), (BookList{make_book("001", "Book", "Author", "key", 1000, 9)}));
}

TEST_F(BookManagerTest, AdminPermissionAllowed) {
    login_admin();

    EXPECT_NO_THROW(book_manager_->select_book(Isbn("001")));

    EXPECT_NO_THROW(book_manager_->modify(
        std::nullopt, BookName("Book"), std::nullopt, std::nullopt, Money{1000}));

    EXPECT_NO_THROW(book_manager_->import(10, Money{100}));

    EXPECT_EQ(show_by_isbn("001"), (BookList{make_book("001", "Book", "", "", 1000, 10)}));

    EXPECT_EQ(buy("001", 1), Money{1000});
}

// ============================================================
// select_book
// ============================================================

TEST_F(BookManagerTest, SelectCreatesMissingBook) {
    login_employee();

    EXPECT_EQ(capture_output([&] { book_manager_->select_book(Isbn("001")); }), "");

    EXPECT_EQ(session_context_->curr_isbn(), Isbn("001"));

    EXPECT_EQ(show_by_isbn("001"), (BookList{make_book("001")}));

    EXPECT_EQ(show_all(), (BookList{make_book("001")}));
}

TEST_F(BookManagerTest, SelectExistingBookPreservesData) {
    login_employee();

    create_book("001", "Book", "Author", "a|b", 1250, 10);

    book_manager_->select_book(Isbn("001"));
    book_manager_->select_book(Isbn("001"));

    EXPECT_EQ(session_context_->curr_isbn(), Isbn("001"));

    EXPECT_EQ(show_all(), (BookList{make_book("001", "Book", "Author", "a|b", 1250, 10)}));
}

TEST_F(BookManagerTest, SelectOverridesCurrentSelection) {
    login_employee();

    book_manager_->select_book(Isbn("001"));
    EXPECT_EQ(session_context_->curr_isbn(), Isbn("001"));

    book_manager_->select_book(Isbn("002"));
    EXPECT_EQ(session_context_->curr_isbn(), Isbn("002"));

    book_manager_->select_book(Isbn("001"));
    EXPECT_EQ(session_context_->curr_isbn(), Isbn("001"));

    EXPECT_EQ(show_all(), (BookList{make_book("001"), make_book("002")}));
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

    EXPECT_EQ(show_by_isbn("001"), (BookList{make_book("001")}));
}

// ============================================================
// modify: basic behavior
// ============================================================

TEST_F(BookManagerTest, ModifyRequiresSelectedBook) {
    login_employee();

    EXPECT_THROW(book_manager_->modify(
                     std::nullopt, BookName("NewName"), std::nullopt, std::nullopt, std::nullopt),
                 BookStoreError);

    EXPECT_TRUE(show_all().empty());
}

TEST_F(BookManagerTest, ModifySingleFieldPreservesOtherFields) {
    login_employee();

    create_book("001", "Old", "Author", "a|b", 1000, 10);

    book_manager_->modify(std::nullopt, BookName("New"), std::nullopt, std::nullopt, std::nullopt);

    EXPECT_EQ(show_by_isbn("001"), (BookList{make_book("001", "New", "Author", "a|b", 1000, 10)}));

    book_manager_->modify(
        std::nullopt, std::nullopt, Author("NewAuthor"), std::nullopt, std::nullopt);

    EXPECT_EQ(show_by_isbn("001"),
              (BookList{make_book("001", "New", "NewAuthor", "a|b", 1000, 10)}));

    book_manager_->modify(std::nullopt, std::nullopt, std::nullopt, Keywords("c|d"), std::nullopt);

    EXPECT_EQ(show_by_isbn("001"),
              (BookList{make_book("001", "New", "NewAuthor", "c|d", 1000, 10)}));

    book_manager_->modify(std::nullopt, std::nullopt, std::nullopt, std::nullopt, Money{2550});

    EXPECT_EQ(show_by_isbn("001"),
              (BookList{make_book("001", "New", "NewAuthor", "c|d", 2550, 10)}));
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

    EXPECT_TRUE(show_by_isbn("001").empty());

    EXPECT_EQ(show_by_isbn("002"),
              (BookList{make_book("002", "New", "NewAuthor", "z|a|m", 2550, 10)}));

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

    EXPECT_EQ(show_by_isbn("001"),
              (BookList{make_book("001", "Book", "Author", "z|a|m", 1000, 0)}));

    book_manager_->modify(
        std::nullopt, std::nullopt, std::nullopt, Keywords("m|z|a"), std::nullopt);

    const BookList expected{make_book("001", "Book", "Author", "m|z|a", 1000, 0)};

    EXPECT_EQ(show_by_isbn("001"), expected);
    EXPECT_EQ(show_by_keyword("m"), expected);
    EXPECT_EQ(show_by_keyword("z"), expected);
    EXPECT_EQ(show_by_keyword("a"), expected);
}

TEST_F(BookManagerTest, ModifySameNonIsbnValuesIsAllowed) {
    login_employee();

    create_book("001", "Book", "Author", "a|b", 1000, 10);

    const BookList expected{make_book("001", "Book", "Author", "a|b", 1000, 10)};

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

    const BookInfo first = make_book("001", "OldName", "OldAuthor", "old|shared", 1000, 10);

    const BookInfo second = make_book("002", "Other", "OtherAuthor", "shared", 2000, 5);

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
    EXPECT_EQ(show_all(), (BookList{first, second}));
    EXPECT_EQ(show_by_isbn("001"), (BookList{first}));
    EXPECT_EQ(show_by_isbn("002"), (BookList{second}));

    // Verify old index entries.
    EXPECT_EQ(show_by_name("OldName"), (BookList{first}));
    EXPECT_EQ(show_by_author("OldAuthor"), (BookList{first}));
    EXPECT_EQ(show_by_keyword("old"), (BookList{first}));
    EXPECT_EQ(show_by_keyword("shared"), (BookList{first, second}));

    // Verify that no new index entries were inserted.
    EXPECT_TRUE(show_by_name("NewName").empty());
    EXPECT_TRUE(show_by_author("NewAuthor").empty());
    EXPECT_TRUE(show_by_keyword("new").empty());

    // Verify current selection.
    EXPECT_EQ(session_context_->curr_isbn(), Isbn("001"));
}

TEST_F(BookManagerTest, ModifySameIsbnIsAtomic) {
    login_employee();

    create_book("001", "Book", "Author", "key", 1000, 10);

    const BookList expected{make_book("001", "Book", "Author", "key", 1000, 10)};

    EXPECT_THROW(
        book_manager_->modify(
            Isbn("001"), BookName("NewName"), Author("NewAuthor"), Keywords("new"), Money{5000}),
        BookStoreError);

    EXPECT_EQ(show_all(), expected);
    EXPECT_EQ(show_by_isbn("001"), expected);

    EXPECT_EQ(show_by_name("Book"), expected);
    EXPECT_EQ(show_by_author("Author"), expected);
    EXPECT_EQ(show_by_keyword("key"), expected);

    EXPECT_TRUE(show_by_name("NewName").empty());
    EXPECT_TRUE(show_by_author("NewAuthor").empty());
    EXPECT_TRUE(show_by_keyword("new").empty());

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

    const BookList expected{make_book("001", "NewName", "NewAuthor", "key", 1000, 0)};

    EXPECT_TRUE(show_by_name("OldName").empty());
    EXPECT_EQ(show_by_name("NewName"), expected);

    EXPECT_TRUE(show_by_author("OldAuthor").empty());
    EXPECT_EQ(show_by_author("NewAuthor"), expected);

    // Unchanged keyword index must remain valid.
    EXPECT_EQ(show_by_keyword("key"), expected);
}

TEST_F(BookManagerTest, ModifyKeywordsUpdatesIndexes) {
    login_employee();

    create_book("001", "Book", "Author", "a|b|c");

    book_manager_->modify(
        std::nullopt, std::nullopt, std::nullopt, Keywords("d|b|e"), std::nullopt);

    const BookList expected{make_book("001", "Book", "Author", "d|b|e", 1000, 0)};

    // Removed keywords.
    EXPECT_TRUE(show_by_keyword("a").empty());
    EXPECT_TRUE(show_by_keyword("c").empty());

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

    const BookInfo old_first = make_book("001", "Shared", "Author", "shared|a", 1000, 0);

    const BookInfo second = make_book("002", "Shared", "Author", "shared|b", 1000, 0);

    ASSERT_EQ(show_by_name("Shared"), (BookList{old_first, second}));
    ASSERT_EQ(show_by_author("Author"), (BookList{old_first, second}));
    ASSERT_EQ(show_by_keyword("shared"), (BookList{old_first, second}));

    book_manager_->select_book(Isbn("001"));

    book_manager_->modify(
        std::nullopt, BookName("New"), Author("NewAuthor"), Keywords("new"), std::nullopt);

    const BookInfo first = make_book("001", "New", "NewAuthor", "new", 1000, 0);

    // Removing one book's index entries must not remove
    // entries belonging to another book with the same key.
    EXPECT_EQ(show_by_name("Shared"), (BookList{second}));
    EXPECT_EQ(show_by_name("New"), (BookList{first}));

    EXPECT_EQ(show_by_author("Author"), (BookList{second}));
    EXPECT_EQ(show_by_author("NewAuthor"), (BookList{first}));

    EXPECT_EQ(show_by_keyword("shared"), (BookList{second}));
    EXPECT_TRUE(show_by_keyword("a").empty());
    EXPECT_EQ(show_by_keyword("b"), (BookList{second}));
    EXPECT_EQ(show_by_keyword("new"), (BookList{first}));

    EXPECT_EQ(show_all(), (BookList{first, second}));
}

TEST_F(BookManagerTest, ModifyIsbnMigratesAllIndexes) {
    login_employee();

    create_book("001", "Book", "Author", "a|b", 1250, 10);

    book_manager_->modify(Isbn("003"), std::nullopt, std::nullopt, std::nullopt, std::nullopt);

    const BookList expected{make_book("003", "Book", "Author", "a|b", 1250, 10)};

    EXPECT_EQ(show_all(), expected);
    EXPECT_TRUE(show_by_isbn("001").empty());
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

    const BookList expected{make_book("002", "NewName", "NewAuthor", "new|shared", 2000, 0)};

    EXPECT_EQ(show_all(), expected);

    EXPECT_TRUE(show_by_isbn("001").empty());
    EXPECT_EQ(show_by_isbn("002"), expected);

    EXPECT_TRUE(show_by_name("OldName").empty());
    EXPECT_EQ(show_by_name("NewName"), expected);

    EXPECT_TRUE(show_by_author("OldAuthor").empty());
    EXPECT_EQ(show_by_author("NewAuthor"), expected);

    EXPECT_TRUE(show_by_keyword("old").empty());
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

    const BookList expected{
        make_book("002", "Shared", "Author", "key", 1000, 0),
        make_book("003", "Shared", "Author", "key", 1000, 0),
    };

    EXPECT_TRUE(show_by_isbn("001").empty());

    EXPECT_EQ(show_all(), expected);
    EXPECT_EQ(show_by_name("Shared"), expected);
    EXPECT_EQ(show_by_author("Author"), expected);
    EXPECT_EQ(show_by_keyword("key"), expected);
}

TEST_F(BookManagerTest, ModifyPricePreservesIndexes) {
    login_employee();

    create_book("001", "Book", "Author", "a|b");

    book_manager_->modify(std::nullopt, std::nullopt, std::nullopt, std::nullopt, Money{2500});

    const BookList expected{make_book("001", "Book", "Author", "a|b", 2500, 0)};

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

    EXPECT_TRUE(show_all().empty());
}

TEST_F(BookManagerTest, ImportIncreasesStockWithoutChangingPrice) {
    login_employee();

    create_book("001", "Book", "Author", "key", 1250);

    EXPECT_EQ(capture_output([&] { book_manager_->import(10, Money{5000}); }), "");

    EXPECT_EQ(show_by_isbn("001"), (BookList{make_book("001", "Book", "Author", "key", 1250, 10)}));

    EXPECT_EQ(capture_output([&] { book_manager_->import(5, Money{3000}); }), "");

    const BookList expected{make_book("001", "Book", "Author", "key", 1250, 15)};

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

    EXPECT_EQ(show_by_isbn("001"), (BookList{make_book("001", "First", "Author", "key", 1000, 8)}));

    EXPECT_EQ(show_by_isbn("002"),
              (BookList{make_book("002", "Second", "Author", "key", 2000, 10)}));
}

TEST_F(BookManagerTest, ImportNewlySelectedBook) {
    login_employee();

    book_manager_->select_book(Isbn("001"));

    EXPECT_EQ(capture_output([&] { book_manager_->import(10, Money{1000}); }), "");

    EXPECT_EQ(show_by_isbn("001"), (BookList{make_book("001", "", "", "", 0, 10)}));
}

// ============================================================
// buy_book
// ============================================================

TEST_F(BookManagerTest, BuyDeductsStockAndReturnsTotalPriceWithoutStdout) {
    login_employee();

    create_book("001", "Book", "Author", "key", 1250, 10);

    session_context_->pop_session();

    login_customer();

    // Customers can buy without selecting a book.
    ASSERT_FALSE(session_context_->curr_isbn().has_value());

    Money total{0};
    EXPECT_EQ(capture_output([&] { total = buy("001", 3); }), "");
    EXPECT_EQ(total, Money{3750});

    const BookList expected{make_book("001", "Book", "Author", "key", 1250, 7)};

    EXPECT_EQ(show_by_isbn("001"), expected);
    EXPECT_EQ(show_by_name("Book"), expected);
    EXPECT_EQ(show_by_author("Author"), expected);
    EXPECT_EQ(show_by_keyword("key"), expected);

    EXPECT_FALSE(session_context_->curr_isbn().has_value());
}

TEST_F(BookManagerTest, BuyEntireStockIsAllowed) {
    login_employee();

    create_book("001", "Book", "Author", "key", 1000, 5);

    EXPECT_EQ(buy("001", 5), Money{5000});

    EXPECT_EQ(show_by_isbn("001"), (BookList{make_book("001", "Book", "Author", "key", 1000, 0)}));
}

TEST_F(BookManagerTest, BuyMissingBookFailsWithoutOutput) {
    login_customer();

    EXPECT_EQ(capture_output([&] {
                  EXPECT_THROW(book_manager_->buy_book(Isbn("missing"), 1), BookStoreError);
              }),
              "");

    EXPECT_TRUE(show_by_isbn("missing").empty());
    EXPECT_TRUE(show_all().empty());
}

TEST_F(BookManagerTest, BuyInsufficientStockFailsWithoutSideEffects) {
    login_employee();

    create_book("001", "Book", "Author", "key", 1000, 5);

    const BookList expected{make_book("001", "Book", "Author", "key", 1000, 5)};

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

    EXPECT_EQ(show_by_isbn("001"), (BookList{make_book("001", "Book", "Author", "key", 1000, 0)}));
}

TEST_F(BookManagerTest, BuyZeroPriceBookIsAllowed) {
    login_employee();

    create_book("001", "FreeBook", "Author", "key", 0, 5);

    EXPECT_EQ(buy("001", 2), Money{0});

    EXPECT_EQ(show_by_isbn("001"), (BookList{make_book("001", "FreeBook", "Author", "key", 0, 3)}));
}

TEST_F(BookManagerTest, BuyLargeTotalPrice) {
    login_employee();

    // Total price in cents exceeds the 32-bit integer range.
    create_book("001", "Expensive", "Author", "key", Money{1000000000LL}, 10);

    EXPECT_EQ(buy("001", 5), Money{5000000000LL});

    EXPECT_EQ(show_by_isbn("001"),
              (BookList{make_book("001", "Expensive", "Author", "key", Money{1000000000LL}, 5)}));
}

TEST_F(BookManagerTest, BuyPreservesCurrentSelection) {
    login_employee();

    create_book("001", "First", "Author", "key", 1000, 5);
    create_book("002", "Second", "Author", "key", 2000, 5);

    ASSERT_EQ(session_context_->curr_isbn(), Isbn("002"));

    EXPECT_EQ(buy("001", 1), Money{1000});

    EXPECT_EQ(session_context_->curr_isbn(), Isbn("002"));

    EXPECT_EQ(show_by_isbn("001"), (BookList{make_book("001", "First", "Author", "key", 1000, 4)}));

    EXPECT_EQ(show_by_isbn("002"),
              (BookList{make_book("002", "Second", "Author", "key", 2000, 5)}));
}

TEST_F(BookManagerTest, BuyMultipleTimes) {
    login_employee();

    create_book("001", "Book", "Author", "key", 125, 10);

    EXPECT_EQ(buy("001", 3), Money{375});
    EXPECT_EQ(buy("001", 2), Money{250});
    EXPECT_EQ(buy("001", 5), Money{625});

    EXPECT_EQ(show_by_isbn("001"), (BookList{make_book("001", "Book", "Author", "key", 125, 0)}));

    EXPECT_THROW(book_manager_->buy_book(Isbn("001"), 1), BookStoreError);
}

// ============================================================
// show_book
// ============================================================

TEST_F(BookManagerTest, ShowEmptyDatabase) {
    login_customer();

    BookList books{};
    EXPECT_EQ(capture_output([&] { books = show_all(); }), "");
    EXPECT_TRUE(books.empty());
}

TEST_F(BookManagerTest, ShowAllBooksSortedByIsbn) {
    login_employee();

    create_book("2", "Second", "Author", "key");
    create_book("10", "Tenth", "Author", "key");
    create_book("1", "First", "Author", "key");

    // ISBN ordering is lexicographical, not numerical.
    BookList books{};
    EXPECT_EQ(capture_output([&] { books = show_all(); }), "");
    EXPECT_EQ(books,
              (BookList{
                  make_book("1", "First", "Author", "key", 1000, 0),
                  make_book("10", "Tenth", "Author", "key", 1000, 0),
                  make_book("2", "Second", "Author", "key", 1000, 0),
              }));
}

TEST_F(BookManagerTest, ShowByIsbnUsesExactMatch) {
    login_employee();

    create_book("001");
    create_book("0010");

    EXPECT_EQ(show_by_isbn("001"),
              (BookList{make_book("001", "Book", "Author", "keyword", 1000, 0)}));

    EXPECT_EQ(show_by_isbn("0010"),
              (BookList{make_book("0010", "Book", "Author", "keyword", 1000, 0)}));

    EXPECT_TRUE(show_by_isbn("00").empty());
}

TEST_F(BookManagerTest, ShowBySecondaryIndexesSortedByIsbn) {
    login_employee();

    create_book("003", "Shared", "Author", "key|c");
    create_book("001", "Shared", "Author", "key|a");
    create_book("002", "Shared", "Author", "key|b");

    create_book("004", "Other", "OtherAuthor", "other");

    const BookList expected{
        make_book("001", "Shared", "Author", "key|a", 1000, 0),
        make_book("002", "Shared", "Author", "key|b", 1000, 0),
        make_book("003", "Shared", "Author", "key|c", 1000, 0),
    };

    EXPECT_EQ(show_by_name("Shared"), expected);
    EXPECT_EQ(show_by_author("Author"), expected);
    EXPECT_EQ(show_by_keyword("key"), expected);
}

TEST_F(BookManagerTest, ShowSecondaryIndexesUseExactMatch) {
    login_employee();

    create_book("001", "BookName", "AuthorName", "cpp|programming");

    const BookList expected{make_book("001", "BookName", "AuthorName", "cpp|programming", 1000, 0)};

    EXPECT_TRUE(show_by_name("Book").empty());
    EXPECT_EQ(show_by_name("BookName"), expected);

    EXPECT_TRUE(show_by_author("Author").empty());
    EXPECT_EQ(show_by_author("AuthorName"), expected);

    EXPECT_TRUE(show_by_keyword("cp").empty());
    EXPECT_EQ(show_by_keyword("cpp"), expected);
    EXPECT_EQ(show_by_keyword("programming"), expected);
}

TEST_F(BookManagerTest, ShowNoMatchingResultReturnsEmptyVectorWithoutStdout) {
    login_employee();

    create_book("001");

    EXPECT_EQ(capture_output([&] {
                  EXPECT_TRUE(show_by_isbn("missing").empty());
                  EXPECT_TRUE(show_by_name("missing").empty());
                  EXPECT_TRUE(show_by_author("missing").empty());
                  EXPECT_TRUE(show_by_keyword("missing").empty());
              }),
              "");
}

TEST_F(BookManagerTest, ShowPreservesExactCentPrices) {
    login_employee();

    create_book("001", "Book", "Author", "key", 0);
    create_book("002", "Book", "Author", "key", 1);
    create_book("003", "Book", "Author", "key", 10);
    create_book("004", "Book", "Author", "key", 100);
    create_book("005", "Book", "Author", "key", 12345);

    EXPECT_EQ(show_all(),
              (BookList{
                  make_book("001", "Book", "Author", "key", 0, 0),
                  make_book("002", "Book", "Author", "key", 1, 0),
                  make_book("003", "Book", "Author", "key", 10, 0),
                  make_book("004", "Book", "Author", "key", 100, 0),
                  make_book("005", "Book", "Author", "key", 12345, 0),
              }));
}

TEST_F(BookManagerTest, ShowPreservesEmptyFields) {
    login_employee();

    book_manager_->select_book(Isbn("001"));
    book_manager_->select_book(Isbn("002"));

    book_manager_->modify(std::nullopt, BookName("Book"), std::nullopt, std::nullopt, std::nullopt);

    book_manager_->select_book(Isbn("003"));

    book_manager_->modify(std::nullopt, std::nullopt, Author("Author"), std::nullopt, std::nullopt);

    EXPECT_EQ(show_all(),
              (BookList{
                  make_book("001"),
                  make_book("002", "Book"),
                  make_book("003", "", "Author"),
              }));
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

    EXPECT_EQ(buy("002", 3), Money{3750});

    reset_runtime();

    // Sessions must not persist across restarts.
    EXPECT_EQ(session_context_->curr_privilege(), Privilege::GUEST);

    EXPECT_FALSE(session_context_->curr_isbn().has_value());

    login_employee();

    EXPECT_FALSE(session_context_->curr_isbn().has_value());

    const BookList expected{make_book("002", "New", "NewAuthor", "b|a", 1250, 12)};

    // Verify persisted primary database.
    EXPECT_EQ(show_all(), expected);
    EXPECT_TRUE(show_by_isbn("001").empty());
    EXPECT_EQ(show_by_isbn("002"), expected);

    // Verify persisted name index.
    EXPECT_TRUE(show_by_name("Old").empty());
    EXPECT_EQ(show_by_name("New"), expected);

    // Verify persisted author index.
    EXPECT_TRUE(show_by_author("OldAuthor").empty());
    EXPECT_EQ(show_by_author("NewAuthor"), expected);

    // Verify persisted keyword index.
    EXPECT_TRUE(show_by_keyword("old").empty());
    EXPECT_EQ(show_by_keyword("a"), expected);
    EXPECT_EQ(show_by_keyword("b"), expected);

    // Existing persisted books must remain editable.
    book_manager_->select_book(Isbn("002"));

    EXPECT_EQ(session_context_->curr_isbn(), Isbn("002"));

    book_manager_->import(3, Money{100});

    EXPECT_EQ(show_by_isbn("002"),
              (BookList{make_book("002", "New", "NewAuthor", "b|a", 1250, 15)}));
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

    const BookInfo first = make_book("001", "First", "Author", "a", 1000, 10);

    const BookInfo second = make_book("002", "Second", "Author", "b", 2000, 5);

    EXPECT_EQ(show_all(), (BookList{first, second}));

    EXPECT_EQ(show_by_name("First"), (BookList{first}));
    EXPECT_EQ(show_by_name("Second"), (BookList{second}));
    EXPECT_EQ(show_by_author("Author"), (BookList{first, second}));
    EXPECT_EQ(show_by_keyword("a"), (BookList{first}));
    EXPECT_EQ(show_by_keyword("b"), (BookList{second}));

    EXPECT_TRUE(show_by_name("New").empty());
    EXPECT_TRUE(show_by_author("NewAuthor").empty());
    EXPECT_TRUE(show_by_keyword("new").empty());
}
