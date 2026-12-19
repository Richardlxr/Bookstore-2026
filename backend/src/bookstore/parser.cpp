#include "bookstore/parser.h"
#include "bookstore/account_manager.h"
#include "bookstore/book_manager.h"
#include "bookstore/log_manager.h"
#include "bookstore/types.h"
#include "bookstore/validator.h"
#include "error/error.h"
#include <algorithm>
#include <iomanip>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>

namespace bookstore {

namespace {

std::string_view privilege_to_string(Privilege privilege) {
    switch (privilege) {
        case Privilege::GUEST:
            return "GUEST(0)";
        case Privilege::CUSTOMER:
            return "CUSTOMER(1)";
        case Privilege::EMPLOYEE:
            return "EMPLOYEE(3)";
        case Privilege::ADMIN:
            return "ADMIN(7)";
    }
    return "UNKNOWN";
}

std::string_view behavior_to_string(BehaviorType behavior) {
    switch (behavior) {
        case BehaviorType::SU:
            return "SU";
        case BehaviorType::LOGOUT:
            return "LOGOUT";
        case BehaviorType::REGISTER:
            return "REGISTER";
        case BehaviorType::PASSWD:
            return "PASSWD";
        case BehaviorType::USERADD:
            return "USERADD";
        case BehaviorType::DELETE:
            return "DELETE";
        case BehaviorType::SELECT:
            return "SELECT";
        case BehaviorType::MODIFY:
            return "MODIFY";
        case BehaviorType::IMPORT:
            return "IMPORT";
        case BehaviorType::BUY:
            return "BUY";
    }
    return "UNKNOWN";
}

std::string format_operator(const UserId& operator_id) {
    return operator_id.size() == 0 ? "<guest>" : std::string(operator_id.c_str());
}

std::string format_log_target(const Log& entry) {
    if (entry.user_id.has_value() && entry.isbn.has_value()) {
        return "user=" + std::string(entry.user_id->c_str()) +
               ", isbn=" + std::string(entry.isbn->c_str());
    }
    if (entry.user_id.has_value()) {
        return "user=" + std::string(entry.user_id->c_str());
    }
    if (entry.isbn.has_value()) {
        return "isbn=" + std::string(entry.isbn->c_str());
    }
    return "-";
}

std::string format_signed_amount(bool is_income, Money money) {
    return (is_income ? "+" : "-") + format_money(money);
}

std::string format_net_profit(Money net_profit) {
    if (net_profit > 0) {
        return "+" + format_money(net_profit);
    }
    return format_money(net_profit);
}

} // namespace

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
        out_ << '\n';
        return;
    }

    out_ << "+ " << format_money(ans.first) << " - " << format_money(ans.second) << '\n';
}

void Parser::report_finance() {
    const FinanceReport report = log_manager_.report_finance();

    std::ostringstream buf{};
    buf << "==================== Finance Report ====================\n"
        << "Records      : " << report.total_record_count << '\n'
        << "Total Income : + " << format_money(report.total_income) << '\n'
        << "Total Cost   : - " << format_money(report.total_cost) << '\n'
        << "Net Profit   : " << format_net_profit(report.net_profit) << '\n'
        << "--------------------------------------------------------\n";

    if (report.finance_logs.empty()) {
        buf << "(No financial transactions recorded)\n";
    } else {
        std::size_t id_w = 2;
        std::size_t op_w = 8;
        std::size_t isbn_w = 4;
        std::size_t qty_w = 3;
        std::size_t amt_w = 6;

        for (const auto& entry : report.finance_logs) {
            id_w = std::max(id_w, std::to_string(entry.id).size());
            op_w = std::max(op_w, format_operator(entry.operator_id).size());
            isbn_w = std::max(isbn_w, entry.isbn.size());
            qty_w = std::max(qty_w, std::to_string(entry.quantity).size());
            amt_w = std::max(amt_w, format_signed_amount(entry.is_income, entry.money).size());
        }

        buf << std::left << std::setw(static_cast<int>(id_w)) << "ID" << " | " << std::setw(6)
            << "Type" << " | " << std::setw(static_cast<int>(op_w)) << "Operator" << " | "
            << std::setw(static_cast<int>(isbn_w)) << "ISBN" << " | " << std::right
            << std::setw(static_cast<int>(qty_w)) << "Qty" << " | "
            << std::setw(static_cast<int>(amt_w)) << "Amount" << '\n';

        for (const auto& entry : report.finance_logs) {
            buf << std::left << std::setw(static_cast<int>(id_w)) << entry.id << " | "
                << std::setw(6) << (entry.is_income ? "SALE" : "IMPORT") << " | "
                << std::setw(static_cast<int>(op_w)) << format_operator(entry.operator_id) << " | "
                << std::setw(static_cast<int>(isbn_w)) << entry.isbn << " | " << std::right
                << std::setw(static_cast<int>(qty_w)) << entry.quantity << " | "
                << std::setw(static_cast<int>(amt_w))
                << format_signed_amount(entry.is_income, entry.money) << '\n';
        }
    }

    buf << "========================================================\n";
    out_ << buf.str();
}

void Parser::report_employee() {
    const EmployeeReport report = log_manager_.report_employee();

    std::ostringstream buf{};
    buf << "=================== Employee Report ====================\n"
        << "Employees        : " << report.employees.size() << '\n'
        << "Total Operations : " << report.total_operation_count << '\n'
        << "--------------------------------------------------------\n";

    if (report.employees.empty()) {
        buf << "(No employee operations recorded)\n";
    } else {
        for (const auto& employee : report.employees) {
            buf << "[Employee: " << employee.operator_id
                << " | Operations: " << employee.operation_count << "]\n";

            for (const auto& op : employee.operations) {
                buf << "  #" << std::left << std::setw(6) << op.log_id << ' ' << std::setw(8)
                    << behavior_to_string(op.behavior_type) << ' ' << format_log_target(op) << '\n';
            }
        }
    }

    buf << "========================================================\n";
    out_ << buf.str();
}

void Parser::log() {
    const SystemLog system_log = log_manager_.show_log();

    std::ostringstream buf{};
    buf << "====================== System Log ======================\n"
        << "[Operation Logs: " << system_log.operation_logs.size() << "]\n";

    if (system_log.operation_logs.empty()) {
        buf << "  (No operations recorded)\n";
    } else {
        std::size_t op_w = 8;
        for (const auto& entry : system_log.operation_logs) {
            op_w = std::max(op_w, format_operator(entry.operator_id).size());
        }

        for (const auto& entry : system_log.operation_logs) {
            buf << "  #" << std::left << std::setw(6) << entry.log_id << ' '
                << std::setw(static_cast<int>(op_w)) << format_operator(entry.operator_id) << ' '
                << std::setw(11) << privilege_to_string(entry.operator_privilege) << ' '
                << std::setw(8) << behavior_to_string(entry.behavior_type) << ' '
                << format_log_target(entry) << '\n';
        }
    }

    buf << "--------------------------------------------------------\n"
        << "[Finance Logs: " << system_log.finance_logs.size() << "]\n";

    if (system_log.finance_logs.empty()) {
        buf << "  (No financial transactions recorded)\n";
    } else {
        std::size_t op_w = 8;
        std::size_t isbn_w = 4;
        for (const auto& entry : system_log.finance_logs) {
            op_w = std::max(op_w, format_operator(entry.operator_id).size());
            isbn_w = std::max(isbn_w, entry.isbn.size());
        }

        for (const auto& entry : system_log.finance_logs) {
            buf << "  #" << std::left << std::setw(6) << entry.id << ' ' << std::setw(6)
                << (entry.is_income ? "SALE" : "IMPORT") << ' ' << std::setw(static_cast<int>(op_w))
                << format_operator(entry.operator_id)
                << " isbn=" << std::setw(static_cast<int>(isbn_w)) << entry.isbn
                << " qty=" << std::setw(6) << entry.quantity << ' '
                << format_signed_amount(entry.is_income, entry.money) << '\n';
        }
    }

    buf << "========================================================\n";
    out_ << buf.str();
}

} // namespace bookstore
