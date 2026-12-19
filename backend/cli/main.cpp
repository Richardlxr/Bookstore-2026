#include "bookstore/account_manager.h"
#include "bookstore/book_manager.h"
#include "bookstore/log_manager.h"
#include "bookstore/parser.h"
#include "bookstore/session_context.h"
#include <iostream>
#include <string>
int main() {
    const std::string account_manager_path = "data/account";
    const std::string book_manager_path = "data/book";
    const std::string log_manager_path = "data/log";

    bookstore::SessionContext session_context;

    bookstore::LogManager log_manager(log_manager_path, session_context);
    bookstore::AccountManager account_manager(account_manager_path, session_context, log_manager);
    bookstore::BookManager book_manager(book_manager_path, session_context, log_manager);

    bookstore::Parser parser(account_manager, book_manager, log_manager);

    parser.parse_input();
    return 0;
}
