#include "bookstore/book_manager.h"
#include "bookstore/log_manager.h"
#include "bookstore/session_context.h"
#include <algorithm>

namespace bookstore {

BookManager::BookManager(const std::string& logic_path,
                         SessionContext& session_context,
                         LogManager& log_manager)
    : book_info_logic_path_(logic_path), name_index_logic_path_(logic_path + "_name_index"),
      author_index_logic_path_(logic_path + "_author_index"),
      keyword_index_logic_path_(logic_path + "_keyword_index"), book_db_(logic_path),
      session_context_(session_context), log_manager_(log_manager),
      name_index_(name_index_logic_path_), author_index_(author_index_logic_path_),
      keyword_index_(keyword_index_logic_path_) {}

std::vector<BookInfo> BookManager::show_book(const std::optional<Isbn>& isbn,
                                             const std::optional<BookName>& book_name,
                                             const std::optional<Author>& author,
                                             const std::optional<Keyword>& keyword) {
    session_context_.require_privilege(Privilege::CUSTOMER);

    std::vector<BookInfo> result{};

    if (!isbn.has_value() && !book_name.has_value() && !author.has_value() &&
        !keyword.has_value()) {
        if (book_db_.size() == 0) {
            return result;
        }
        for (const auto& entry : book_db_) {
            result.push_back(entry.value);
        }
        return result;
    }

    std::vector<Isbn> found_isbn{};

    if (isbn.has_value()) {
        found_isbn.push_back(isbn.value());
    }

    if (book_name.has_value()) {
        auto it = name_index_.find(book_name.value());
        found_isbn = it;
    }

    if (author.has_value()) {
        auto it = author_index_.find(author.value());
        found_isbn = it;
    }

    if (keyword.has_value()) {
        auto it = keyword_index_.find(keyword.value());
        found_isbn = it;
    }

    std::sort(
        found_isbn.begin(), found_isbn.end(), [](const Isbn& a, const Isbn& b) { return a < b; });

    if (found_isbn.empty()) {
        return result;
    }

    for (const auto& it : found_isbn) {
        auto book_vec = book_db_.find(it);
        if (!book_vec.empty()) {
            result.push_back(book_vec[0]);
        }
    }

    return result;
}

Money BookManager::buy_book(const Isbn& isbn, std::uint64_t quantity) {
    session_context_.require_privilege(Privilege::CUSTOMER);

    const auto user_id = session_context_.curr_user_id();

    if (!user_id.has_value()) {
        throw BookStoreError("Invalid login state");
    }

    const auto books = book_db_.find(isbn);

    if (books.empty()) {
        throw BookStoreError("Book doesn't exist");
    }

    if (books.size() > 1) {
        throw BookStoreError("Multiple books with the same ISBN");
    }

    const auto& old_info = books[0];

    if (old_info.stock < quantity) {
        throw BookStoreError("Insufficient stock");
    }

    BookInfo new_info = old_info;
    new_info.stock -= quantity;

    const Money total_price = static_cast<std::int64_t>(quantity) * old_info.price;

    book_db_.modify({isbn, old_info}, {isbn, new_info});

    log_manager_.record_finance(true, total_price, user_id.value(), isbn, quantity);
    log_manager_.record_operation(
        user_id.value(), session_context_.curr_privilege(), BehaviorType::BUY, std::nullopt, isbn);

    return total_price;
}

void BookManager::select_book(const Isbn& isbn) {
    session_context_.require_privilege(Privilege::EMPLOYEE);

    const auto user_id = session_context_.curr_user_id();

    if (!user_id.has_value()) {
        throw BookStoreError("Invalid login state");
    }

    auto it = book_db_.find(isbn);
    if (it.empty()) {
        BookInfo book_info{};
        book_info.isbn = isbn;

        book_db_.insert({isbn, book_info});
    }
    if (it.size() > 1) {
        throw BookStoreError("One isbn,multiple books,");
    }
    session_context_.select_book(isbn);

    log_manager_.record_operation(user_id.value(),
                                  session_context_.curr_privilege(),
                                  BehaviorType::SELECT,
                                  std::nullopt,
                                  isbn);
}

void BookManager::modify(const std::optional<Isbn>& isbn,
                         const std::optional<BookName>& book_name,
                         const std::optional<Author>& author,
                         const std::optional<Keywords>& keywords,
                         std::optional<Money> price) {
    session_context_.require_privilege(Privilege::EMPLOYEE);

    const auto user_id = session_context_.curr_user_id();

    if (!user_id.has_value()) {
        throw BookStoreError("Invalid login state");
    }

    auto curr_selected = session_context_.curr_isbn();

    if (!curr_selected.has_value()) {
        throw BookStoreError("No book selected");
    }

    const auto& current_isbn = curr_selected.value();

    auto it = book_db_.find(current_isbn);

    if (it.empty()) {
        throw BookStoreError("Book doesn't exist");
    }

    if (it.size() > 1) {
        throw BookStoreError("One isbn, multiple books");
    }

    const auto& old_info = it[0];
    BookInfo new_info = old_info;

    if (isbn.has_value()) {
        if (isbn.value() == current_isbn) {
            throw BookStoreError("ISBN already exists");
        }

        if (!book_db_.find(isbn.value()).empty()) {
            throw BookStoreError("ISBN already exists");
        }

        new_info.isbn = isbn.value();
    }

    if (book_name.has_value()) {
        new_info.name = book_name.value();
    }

    if (author.has_value()) {
        new_info.author = author.value();
    }

    if (keywords.has_value()) {
        new_info.keywords = keywords.value();
    }

    if (price.has_value()) {
        new_info.price = price.value();
    }

    if (book_name.has_value() || isbn.has_value()) {
        if (!(old_info.name == BookName{})) {
            name_index_.erase({old_info.name, old_info.isbn});
        }

        if (!(new_info.name == BookName{})) {
            name_index_.insert({new_info.name, new_info.isbn});
        }
    }

    if (author.has_value() || isbn.has_value()) {
        if (!(old_info.author == Author{})) {
            author_index_.erase({old_info.author, old_info.isbn});
        }

        if (!(new_info.author == Author{})) {
            author_index_.insert({new_info.author, new_info.isbn});
        }
    }

    if (keywords.has_value() || isbn.has_value()) {
        auto old_keywords = split_keywords(old_info.keywords);
        auto new_keywords = split_keywords(new_info.keywords);

        for (const auto& kwd : old_keywords) {
            keyword_index_.erase({kwd, old_info.isbn});
        }

        for (const auto& kwd : new_keywords) {
            keyword_index_.insert({kwd, new_info.isbn});
        }
    }

    book_db_.modify({old_info.isbn, old_info}, {new_info.isbn, new_info});

    if (isbn.has_value()) {
        session_context_.update_isbn(current_isbn, new_info.isbn);
    }

    log_manager_.record_operation(user_id.value(),
                                  session_context_.curr_privilege(),
                                  BehaviorType::MODIFY,
                                  std::nullopt,
                                  new_info.isbn);
}

void BookManager::import(std::uint64_t quantity, const Money& total_cost) {
    session_context_.require_privilege(Privilege::EMPLOYEE);

    const auto user_id = session_context_.curr_user_id();
    const auto isbn = session_context_.curr_isbn();

    if (!user_id.has_value()) {
        throw BookStoreError("Invalid login state");
    }

    if (!isbn.has_value()) {
        throw BookStoreError("No book selected");
    }

    const auto books = book_db_.find(isbn.value());

    if (books.empty()) {
        throw BookStoreError("Book doesn't exist");
    }

    if (books.size() > 1) {
        throw BookStoreError("Multiple books with the same ISBN");
    }

    const auto& old_info = books[0];
    BookInfo new_info = old_info;
    new_info.stock += quantity;

    book_db_.modify({old_info.isbn, old_info}, {new_info.isbn, new_info});

    log_manager_.record_finance(false, total_cost, user_id.value(), isbn.value(), quantity);
    log_manager_.record_operation(user_id.value(),
                                  session_context_.curr_privilege(),
                                  BehaviorType::IMPORT,
                                  std::nullopt,
                                  isbn.value());
}

} // namespace bookstore
