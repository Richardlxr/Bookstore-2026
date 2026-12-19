#include "bookstore/parser.h"
#include "bookstore/account_manager.h"
#include "bookstore/book_manager.h"
#include "bookstore/log_manager.h"
#include "bookstore/types.h"
#include "bookstore/validator.h"
#include "error/error.h"
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
namespace bookstore {

Parser::Parser(AccountManager& account_manager,
               BookManager& book_manager,
               LogManager& log_manager,
               std::istream& in,
               std::ostream& out)
    : account_manager_(account_manager), book_manager_(book_manager), log_manager_(log_manager),
      in_(in), out_(out) {}

Command Parser::identify_command(std::string_view cmd) {
    auto it = COMMAND_MAP.find(std::string(cmd));

    if (it == COMMAND_MAP.end()) {
        return Command::UNKNOWN;
    }

    return it->second;
}

void Parser::parse_input() {
    std::string line{};

    auto require = [](bool condition) {
        if (!condition) {
            throw BookStoreError("Invalid arguments");
        }
    };

    while (std::getline(in_, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }

        try {
            require(validator::is_valid_line(line));

            std::istringstream ss(line);
            std::string cmd{};

            if (!(ss >> cmd)) {
                continue;
            }

            auto command = identify_command(cmd);

            switch (command) {
                case Command::QUIT:
                case Command::EXIT: {
                    require(validator::have_no_extra_args(ss));
                    return;
                }

                case Command::SU: {
                    std::string user_id_str{};
                    std::string password_str{};
                    std::optional<Password> password{};

                    require(static_cast<bool>(ss >> user_id_str));
                    require(validator::is_valid_user_id(user_id_str));

                    if (ss >> password_str) {
                        require(validator::is_valid_password(password_str));
                        password.emplace(password_str);
                        require(validator::have_no_extra_args(ss));
                    }

                    login(UserId(user_id_str), password);
                    break;
                }

                case Command::LOGOUT: {
                    require(validator::have_no_extra_args(ss));

                    logout();
                    break;
                }

                case Command::REGISTER: {
                    std::string user_id_str{};
                    std::string password_str{};
                    std::string user_name_str{};

                    require(static_cast<bool>(ss >> user_id_str >> password_str >> user_name_str));

                    require(validator::have_no_extra_args(ss));

                    require(validator::is_valid_user_id(user_id_str));
                    require(validator::is_valid_password(password_str));
                    require(validator::is_valid_username(user_name_str));

                    tourist_register(
                        UserId(user_id_str), Password(password_str), UserName(user_name_str));

                    break;
                }

                case Command::PASSWD: {
                    std::string user_id_str{};
                    std::string first_password{};
                    std::string second_password{};

                    std::optional<Password> curr_passwd{};
                    std::string new_password{};

                    require(static_cast<bool>(ss >> user_id_str >> first_password));

                    if (ss >> second_password) {
                        require(validator::is_valid_password(first_password));

                        curr_passwd.emplace(first_password);
                        new_password = second_password;

                        require(validator::have_no_extra_args(ss));
                    } else {
                        new_password = first_password;
                    }

                    require(validator::is_valid_user_id(user_id_str));
                    require(validator::is_valid_password(new_password));

                    change_password(UserId(user_id_str), Password(new_password), curr_passwd);

                    break;
                }

                case Command::USERADD: {
                    std::string user_id_str{};
                    std::string password_str{};
                    std::string privilege_str{};
                    std::string user_name_str{};

                    require(static_cast<bool>(ss >> user_id_str >> password_str >> privilege_str >>
                                              user_name_str));

                    require(validator::have_no_extra_args(ss));

                    require(validator::is_valid_user_id(user_id_str));
                    require(validator::is_valid_password(password_str));
                    require(validator::is_valid_privilege(privilege_str));
                    require(validator::is_valid_username(user_name_str));

                    auto privilege = static_cast<Privilege>(privilege_str[0] - '0');

                    user_add(UserId(user_id_str),
                             Password(password_str),
                             privilege,
                             UserName(user_name_str));

                    break;
                }

                case Command::DELETE: {
                    std::string user_id_str{};

                    require(static_cast<bool>(ss >> user_id_str));
                    require(validator::have_no_extra_args(ss));
                    require(validator::is_valid_user_id(user_id_str));

                    delete_account(UserId(user_id_str));
                    break;
                }

                case Command::SHOW:
                case Command::MODIFY: {
                    std::optional<Isbn> isbn{};
                    std::optional<BookName> book_name{};
                    std::optional<Author> author{};
                    std::optional<Keyword> keyword{};
                    std::optional<Keywords> keywords{};
                    std::optional<Money> price{};

                    std::string arg{};
                    bool is_show = command == Command::SHOW;

                    // show 不带参数时展示所有图书
                    // modify 则必须带至少一个参数
                    if (!(ss >> arg)) {
                        require(is_show);

                        show_book(isbn, book_name, author, keyword);
                        break;
                    }

                    // 特殊命令：show finance ([Count])?
                    if (is_show && arg == "finance") {
                        std::string count_str{};
                        std::optional<std::size_t> count{};

                        if (ss >> count_str) {
                            count = static_cast<std::size_t>(validator::parse_count(count_str));

                            require(validator::have_no_extra_args(ss));
                        }

                        show_finance(count);
                        break;
                    }

                    do {
                        auto pos = arg.find('=');

                        require(pos != std::string::npos);

                        std::string_view option(arg.data(), pos);
                        std::string_view value(arg.data() + pos + 1, arg.size() - pos - 1);

                        // name、author、keyword 必须带双引号
                        if (option == "-name" || option == "-author" || option == "-keyword") {

                            require(value.size() >= 2);
                            require(value.front() == '"');
                            require(value.back() == '"');

                            value.remove_prefix(1);
                            value.remove_suffix(1);
                        }

                        if (option == "-ISBN") {
                            require(!isbn.has_value());
                            require(validator::is_valid_isbn(value));

                            isbn.emplace(value);

                        } else if (option == "-name") {
                            require(!book_name.has_value());
                            require(validator::is_valid_book_name(value));

                            book_name.emplace(value);

                        } else if (option == "-author") {
                            require(!author.has_value());
                            require(validator::is_valid_author(value));

                            author.emplace(value);

                        } else if (option == "-keyword") {
                            if (is_show) {
                                require(!keyword.has_value());
                                require(validator::is_valid_keyword(value));
                                keyword.emplace(value);
                            } else {
                                require(!keywords.has_value());
                                require(validator::is_valid_keywords(value));
                                keywords.emplace(value);
                            }

                        } else if (option == "-price") {
                            require(!is_show);
                            require(!price.has_value());

                            price.emplace(validator::parse_price(value));

                        } else {
                            throw BookStoreError("Unknown option");
                        }

                        // show 最多接受一个筛选条件
                        if (is_show) {
                            require(validator::have_no_extra_args(ss));
                            break;
                        }

                    } while (ss >> arg);

                    if (is_show) {
                        show_book(isbn, book_name, author, keyword);
                    } else {
                        modify(isbn, book_name, author, keywords, price);
                    }

                    break;
                }

                case Command::BUY: {
                    std::string isbn_str{};
                    std::string quantity_str{};

                    require(static_cast<bool>(ss >> isbn_str >> quantity_str));

                    require(validator::have_no_extra_args(ss));
                    require(validator::is_valid_isbn(isbn_str));

                    auto quantity =
                        static_cast<std::uint64_t>(validator::parse_quantity(quantity_str));

                    buy_book(Isbn(isbn_str), quantity);
                    break;
                }

                case Command::SELECT: {
                    std::string isbn_str{};

                    require(static_cast<bool>(ss >> isbn_str));
                    require(validator::have_no_extra_args(ss));
                    require(validator::is_valid_isbn(isbn_str));

                    select_book(Isbn(isbn_str));
                    break;
                }

                case Command::IMPORT: {
                    std::string quantity_str{};
                    std::string total_cost_str{};

                    require(static_cast<bool>(ss >> quantity_str >> total_cost_str));

                    require(validator::have_no_extra_args(ss));

                    auto quantity =
                        static_cast<std::uint64_t>(validator::parse_quantity(quantity_str));

                    Money total_cost = validator::parse_total_cost(total_cost_str);

                    import(quantity, total_cost);
                    break;
                }

                case Command::LOG: {
                    require(validator::have_no_extra_args(ss));

                    log();
                    break;
                }

                case Command::REPORT: {
                    std::string report_type{};

                    require(static_cast<bool>(ss >> report_type));
                    require(validator::have_no_extra_args(ss));

                    if (report_type == "finance") {
                        report_finance();
                    } else if (report_type == "employee") {
                        report_employee();
                    } else {
                        throw BookStoreError("Unknown report type");
                    }

                    break;
                }

                case Command::UNKNOWN:
                default: {
                    throw BookStoreError("Unknown command");
                }
            }

        } catch (const BookStoreError&) {
            out_ << "Invalid\n";
        }
    }
}
// ==================== Account Commands ====================

void Parser::login(const UserId& user_id, const std::optional<Password>& passwd) {
    account_manager_.su(user_id, passwd);
}

void Parser::logout() { account_manager_.logout(); }

void Parser::tourist_register(const UserId& user_id,
                              const Password& passwd,
                              const UserName& user_name) {
    account_manager_.register_account(user_id, passwd, user_name);
}

void Parser::change_password(const UserId& user_id,
                             const Password& new_passwd,
                             const std::optional<Password>& curr_passwd) {
    account_manager_.change_password(user_id, new_passwd, curr_passwd);
}

void Parser::user_add(const UserId& user_id,
                      const Password& passwd,
                      const Privilege privilege,
                      const UserName& user_name) {
    account_manager_.user_add(user_id, passwd, privilege, user_name);
}

void Parser::delete_account(const UserId& user_id) { account_manager_.delete_account(user_id); }

// ==================== Book Commands ====================

void Parser::show_book(const std::optional<Isbn>& isbn,
                       const std::optional<BookName>& book_name,
                       const std::optional<Author>& author,
                       const std::optional<Keyword>& keyword) {
    auto books = book_manager_.show_book(isbn, book_name, author, keyword);

    if (books.empty()) {
        out_ << '\n';
        return;
    }

    for (const auto& book : books) {
        out_ << book.isbn << '\t' << book.name << '\t' << book.author << '\t' << book.keywords
             << '\t' << format_money(book.price) << '\t' << book.stock << '\n';
    }
}

void Parser::buy_book(const Isbn& isbn, uint64_t quantity) {
    Money total = book_manager_.buy_book(isbn, quantity);
    out_ << format_money(total) << '\n';
}

void Parser::select_book(const Isbn& isbn) { book_manager_.select_book(isbn); }

void Parser::modify(const std::optional<Isbn>& isbn,
                    const std::optional<BookName>& book_name,
                    const std::optional<Author>& author,
                    const std::optional<Keywords>& keywords,
                    std::optional<Money> price) {
    book_manager_.modify(isbn, book_name, author, keywords, price);
}

void Parser::import(uint64_t quantity, const Money& total_cost) {
    book_manager_.import(quantity, total_cost);
}

// ==================== Log & Finance Commands ====================

void Parser::show_finance(std::optional<std::size_t> count) {
    auto ans = log_manager_.show_finance(count);

    if (ans.first == -1 && ans.second == -1) {
        std::cout << '\n';
        return;
    }

    std::cout << "+ " << format_money(ans.first) << " - " << format_money(ans.second) << '\n';
}

void Parser::report_finance() {}

void Parser::report_employee() {}

void Parser::log() {}

} // namespace bookstore
