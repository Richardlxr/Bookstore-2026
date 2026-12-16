#include "bookstore/book_manager.h"

namespace bookstore {

BookManager::BookManager(const std::string& logic_path,
                         const std::string& name_index_logic_path_,
                         const std::string& author_index_logic_path_,
                         const std::string& keyword_index_logic_path_,
                         SessionContext& session_context,
                         LogManager& log_manager)
    : book_info_logic_path_(logic_path), name_index_logic_path_(name_index_logic_path_),
      author_index_logic_path_(author_index_logic_path_),
      keyword_index_logic_path_(keyword_index_logic_path_), account_db_(logic_path),
      session_context_(session_context), log_manager_(log_manager),
      name_index_(name_index_logic_path_), author_index_(author_index_logic_path_),
      keyword_index_(keyword_index_logic_path_) {}

void BookManager::show_book(const std::optional<Isbn>& isbn,
                            const std::optional<BookName>& book_name,
                            const std::optional<Author>& author,
                            const std::optional<Keyword>& keywords) {}

void BookManager::buy_book(const Isbn& isbn, uint64_t quantity) {}

void BookManager::select_book(const Isbn& isbn) {}

void BookManager::modify(const std::optional<Isbn>& isbn,
                         const std::optional<BookName>& book_name,
                         const std::optional<Author>& author,
                         const std::optional<Keyword>& keywords,
                         std::optional<Money> price) {}

void BookManager::import(uint64_t quantity, const Money& total_cost) {}

} // namespace bookstore
