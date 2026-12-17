#include "bookstore/book_manager.h"
#include "bookstore/session_context.h"
#include <algorithm>
#include <iostream>

namespace bookstore {

BookManager::BookManager(const std::string& logic_path,
                         const std::string& name_index_logic_path,
                         const std::string& author_index_logic_path,
                         const std::string& keyword_index_logic_path,
                         SessionContext& session_context,
                         LogManager& log_manager)
    : book_info_logic_path_(logic_path), name_index_logic_path_(name_index_logic_path),
      author_index_logic_path_(author_index_logic_path),
      keyword_index_logic_path_(keyword_index_logic_path), book_db_(logic_path),
      session_context_(session_context), log_manager_(log_manager),
      name_index_(name_index_logic_path), author_index_(author_index_logic_path),
      keyword_index_(keyword_index_logic_path) {}

void BookManager::show_book(const std::optional<Isbn>& isbn,
                            const std::optional<BookName>& book_name,
                            const std::optional<Author>& author,
                            const std::optional<Keyword>& keyword) {
    session_context_.require_privilige(Privilege::CUSTOMER);

    if (!isbn.has_value() && !book_name.has_value() && !author.has_value() &&
        !keyword.has_value()) {
        if (book_db_.size() == 0) {
            std::cout << '\n';
            return;
        }
        for (auto it : book_db_) {
            std::optional<Isbn> _isbn = it.key;
            show_book(_isbn, std::nullopt, std::nullopt, std::nullopt);
        }
        return;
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
        std::cout << '\n';
        return;
    }

    for (const auto& it : found_isbn) {
        auto book_vec = book_db_.find(it);
        if (book_vec.empty()) {
            std::cout << '\n';
        } else {
            auto& book = book_vec[0];

            std::cout << book.isbn << '\t' << book.name << '\t' << book.author << '\t'
                      << book.keywords << '\t' << format_money(book.price) << '\t' << book.stock
                      << '\n';
        }
    }
}

void BookManager::buy_book(const Isbn& isbn, std::uint64_t quantity) {
    session_context_.require_privilige(Privilege::CUSTOMER);
    auto it = book_db_.find(isbn);
    if (it.empty()) {
        throw BookStoreError("Book doesn't exist");
    }

    if (it.size() > 1) {
        throw BookStoreError("One isbn,multiple books.");
    }

    if (it[0].stock < quantity) {
        throw BookStoreError("Insufficient stock");
    }

    BookInfo new_info = it[0];
    new_info.stock -= quantity;

    Money total_price = quantity * new_info.price;

    std::cout << format_money(total_price) << '\n';

    book_db_.modify({isbn, it[0]}, {isbn, new_info});
}

void BookManager::select_book(const Isbn& isbn) {
    session_context_.require_privilige(Privilege::EMPLOYEE);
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
}

void BookManager::modify(const std::optional<Isbn>& isbn,
                         const std::optional<BookName>& book_name,
                         const std::optional<Author>& author,
                         const std::optional<Keywords>& keywords,
                         std::optional<Money> price) {
    session_context_.require_privilige(Privilege::EMPLOYEE);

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
}

void BookManager::import(std::uint64_t quantity, const Money& total_cost) {
    session_context_.require_privilige(Privilege::EMPLOYEE);
    auto curr_selected = session_context_.curr_isbn();
    if (!curr_selected.has_value()) {
        throw BookStoreError("No book selected");
    }

    auto it = book_db_.find(curr_selected.value());

    if (it.empty()) {
        throw BookStoreError("Book doesn't exist");
    }
    if (it.size() > 1) {
        throw BookStoreError("One isbn,multiple books,");
    }

    auto& old_info = it[0];
    BookInfo new_info = it[0];
    new_info.stock += quantity;

    book_db_.modify({old_info.isbn, old_info}, {old_info.isbn, new_info});
}

} // namespace bookstore
