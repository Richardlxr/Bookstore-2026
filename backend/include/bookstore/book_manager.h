#pragma once
#include "bookstore/types.h"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace bookstore {

class SessionContext;
class LogManager;

/**
 * @brief Domain manager for book inventory, secondary indexes, and book transactions
 *
 * Maintains the primary ISBN-keyed book database alongside secondary indexes for
 * book name, author, and keywords, ensuring index consistency and session ISBN
 * synchronization on updates.
 */
class BookManager {
private:
    std::string book_info_logic_path_;
    std::string name_index_logic_path_;
    std::string author_index_logic_path_;
    std::string keyword_index_logic_path_;
    BookInfoDatabase book_db_;
    SessionContext& session_context_;
    LogManager& log_manager_;

    NameIndex name_index_;
    AuthorIndex author_index_;
    KeywordIndex keyword_index_;

public:
    /**
     * @brief Construct a BookManager backed by primary book storage and secondary indexes
     *
     * @param logic_path Logical path prefix for the primary book database
     * @param name_index_logic_path Logical path prefix for the book-name secondary index
     * @param author_index_logic_path Logical path prefix for the author secondary index
     * @param keyword_index_logic_path Logical path prefix for the keyword inverted index
     * @param session_context Reference to the active login session stack
     * @param log_manager Reference to the logging and finance subsystem
     */
    BookManager(const std::string& logic_path,
                const std::string& name_index_logic_path,
                const std::string& author_index_logic_path,
                const std::string& keyword_index_logic_path,
                SessionContext& session_context,
                LogManager& log_manager);

    /**
     * @brief Query books matching an optional single filter, ordered by ISBN ascending ({1})
     *
     * @param isbn Exact ISBN filter (std::nullopt if unused)
     * @param book_name Exact book name filter (std::nullopt if unused)
     * @param author Exact author filter (std::nullopt if unused)
     * @param keyword Single keyword filter (std::nullopt if unused)
     * @return Matching books sorted by ISBN ascending (empty if no book matches)
     * @throws bookstore::BookStoreError if privilege check fails or filter criteria are invalid
     */
    std::vector<BookInfo> show_book(const std::optional<Isbn>& isbn,
                                    const std::optional<BookName>& book_name,
                                    const std::optional<Author>& author,
                                    const std::optional<Keyword>& keyword);

    /**
     * @brief Purchase copies of a book, deduct stock, and record sales revenue ({1})
     *
     * @param isbn ISBN of the book to purchase
     * @param quantity Positive number of copies to purchase
     * @return Total purchase price in cents
     * @throws bookstore::BookStoreError if privilege check fails, book is absent, quantity is invalid, or stock is insufficient
     */
    Money buy_book(const Isbn& isbn, std::uint64_t quantity);

    /**
     * @brief Select a book by ISBN for the current session, creating an empty book record if absent ({3})
     *
     * @param isbn ISBN of the book to select
     * @throws bookstore::BookStoreError if privilege check fails
     */
    void select_book(const Isbn& isbn);

    /**
     * @brief Modify attributes of the currently selected book and update all affected indexes ({3})
     *
     * @param isbn New ISBN (std::nullopt if unchanged)
     * @param book_name New book name (std::nullopt if unchanged)
     * @param author New author (std::nullopt if unchanged)
     * @param keywords New `|`-delimited keyword string (std::nullopt if unchanged)
     * @param price New unit price in cents (std::nullopt if unchanged)
     * @throws bookstore::BookStoreError if privilege check fails, no book is selected, or new attributes violate invariants
     */
    void modify(const std::optional<Isbn>& isbn,
                const std::optional<BookName>& book_name,
                const std::optional<Author>& author,
                const std::optional<Keywords>& keywords,
                std::optional<Money> price);

    /**
     * @brief Restock the currently selected book and record procurement expenditure ({3})
     *
     * @param quantity Positive number of copies imported
     * @param total_cost Positive total procurement cost in cents
     * @throws bookstore::BookStoreError if privilege check fails, no book is selected, or arguments are invalid
     */
    void import(std::uint64_t quantity, const Money& total_cost);
};
} // namespace bookstore
