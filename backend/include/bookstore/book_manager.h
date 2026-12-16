#pragma once
#include "bookstore/types.h"
#include <string>

namespace bookstore {

class SessionContext;
class LogManager;
class BookManager {
private:
    std::string book_info_logic_path_;
    std::string name_index_logic_path_;
    std::string author_index_logic_path_;
    std::string keyword_index_logic_path_;
    BookInfoDatabase account_db_;
    SessionContext& session_context_;
    LogManager& log_manager_;

    NameIndex name_index_;
    AuthorIndex author_index_;
    KeywordIndex keyword_index_;

public:
    BookManager(const std::string& logic_path,
                const std::string& name_index_logic_path_,
                const std::string& author_index_logic_path_,
                const std::string& keyword_index_logic_path_,
                SessionContext& session_context,
                LogManager& log_manager);

    void show_book(const std::optional<Isbn>& isbn,
                   const std::optional<BookName>& book_name,
                   const std::optional<Author>& author,
                   const std::optional<Keyword>& keywords);

    void buy_book(const Isbn& isbn, uint64_t quantity);

    void select_book(const Isbn& isbn);

    void modify(const std::optional<Isbn>& isbn,
                const std::optional<BookName>& book_name,
                const std::optional<Author>& author,
                const std::optional<Keyword>& keywords,
                std::optional<Money> price);

    void import(uint64_t quantity, const Money& total_cost);
};
} // namespace bookstore
