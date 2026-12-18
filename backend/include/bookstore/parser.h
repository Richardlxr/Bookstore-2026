#pragma once
#include "bookstore/types.h"
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <optional>
#include <string_view>

namespace bookstore {

class AccountManager;
class BookManager;
class LogManager;

/**
 * @brief Command-line parser and dispatcher for the bookstore system
 *
 * Reads user commands from an input stream, validates lexical syntax, dispatches
 * operations to the core manager components, and formats CLI output to an output stream.
 */
class Parser {
private:
    AccountManager& account_manager_;
    BookManager& book_manager_;
    LogManager& log_manager_;
    std::istream& in_;
    std::ostream& out_;

public:
    /**
     * @brief Construct a Parser bound to the core bookstore subsystems and I/O streams
     *
     * @param account_manager Reference to the account management subsystem
     * @param book_manager Reference to the book management subsystem
     * @param log_manager Reference to the logging and finance subsystem
     * @param in Input stream to read commands from (defaults to std::cin)
     * @param out Output stream to write CLI results to (defaults to std::cout)
     */
    Parser(AccountManager& account_manager,
           BookManager& book_manager,
           LogManager& log_manager,
           std::istream& in = std::cin,
           std::ostream& out = std::cout);

    /**
     * @brief Map a command keyword token to its corresponding Command enum value
     *
     * @param cmd Raw command keyword token
     * @return Matched Command value, or Command::UNKNOWN if unrecognized
     */
    static Command identify_command(std::string_view cmd);

    /**
     * @brief Run the main input loop, parsing and dispatching commands until EOF or exit
     */
    void parse_input();

    // ==================== Account Commands ====================

    /**
     * @brief Log in to an account and push it onto the login stack ({0} `su [UserID] ([Password])?`)
     *
     * @param user_id Target account user ID
     * @param passwd Account password (std::nullopt if omitted when current privilege exceeds target privilege)
     */
    void login(const UserId& user_id, const std::optional<Password>& passwd = std::nullopt);

    /**
     * @brief Log out the most recently logged-in account ({1} `logout`)
     */
    void logout();

    /**
     * @brief Register a new customer account with privilege {1} ({0} `register [UserID] [Password] [Username]`)
     *
     * @param user_id Unique user ID for the new account
     * @param passwd Password for the new account
     * @param user_name Display username for the new account
     */
    void tourist_register(const UserId& user_id, const Password& passwd, const UserName& user_name);

    /**
     * @brief Change the password of an existing account ({1} `passwd [UserID] ([CurrentPassword])? [NewPassword]`)
     *
     * @param user_id Target account user ID
     * @param new_passwd New password to set
     * @param curr_passwd Current password (std::nullopt if omitted by {7} admin accounts)
     */
    void change_password(const UserId& user_id,
                         const Password& new_passwd,
                         const std::optional<Password>& curr_passwd = std::nullopt);

    /**
     * @brief Create a new account with a privilege strictly lower than the current account ({3} `useradd [UserID] [Password] [Privilege] [Username]`)
     *
     * @param user_id Unique user ID for the new account
     * @param passwd Password for the new account
     * @param privilege Privilege level of the new account
     * @param user_name Display username for the new account
     */
    void user_add(const UserId& user_id,
                  const Password& passwd,
                  const Privilege privilege,
                  const UserName& user_name);

    /**
     * @brief Delete an existing account that is not currently logged in ({7} `delete [UserID]`)
     *
     * @param user_id User ID of the account to delete
     */
    void delete_account(const UserId& user_id);

    // ==================== Book Commands ====================

    /**
     * @brief Query and display books matching an optional single filter, sorted by ISBN ascending
     *        ({1} `show (-ISBN=[ISBN] | -name="[BookName]" | -author="[Author]" | -keyword="[Keyword]")?`)
     *
     * @param isbn Exact ISBN filter (std::nullopt if unused)
     * @param book_name Exact book name filter (std::nullopt if unused)
     * @param author Exact author filter (std::nullopt if unused)
     * @param keyword Single keyword filter (std::nullopt if unused)
     */
    void show_book(const std::optional<Isbn>& isbn = std::nullopt,
                   const std::optional<BookName>& book_name = std::nullopt,
                   const std::optional<Author>& author = std::nullopt,
                   const std::optional<Keyword>& keyword = std::nullopt);

    /**
     * @brief Purchase a positive quantity of a book and print the total cost ({1} `buy [ISBN] [Quantity]`)
     *
     * @param isbn ISBN of the book to purchase
     * @param quantity Number of copies to buy
     */
    void buy_book(const Isbn& isbn, uint64_t quantity);

    /**
     * @brief Select a book by ISBN for the current session, creating an empty record if absent ({3} `select [ISBN]`)
     *
     * @param isbn ISBN of the book to select
     */
    void select_book(const Isbn& isbn);

    /**
     * @brief Modify one or more attributes of the currently selected book
     *        ({3} `modify (-ISBN=[ISBN] | -name="[BookName]" | -author="[Author]" | -keyword="[Keyword]" | -price=[Price])+`)
     *
     * @param isbn New ISBN (std::nullopt if unchanged)
     * @param book_name New book name (std::nullopt if unchanged)
     * @param author New author (std::nullopt if unchanged)
     * @param keywords New `|`-delimited keyword string (std::nullopt if unchanged)
     * @param price New unit price in cents (std::nullopt if unchanged)
     */
    void modify(const std::optional<Isbn>& isbn = std::nullopt,
                const std::optional<BookName>& book_name = std::nullopt,
                const std::optional<Author>& author = std::nullopt,
                const std::optional<Keywords>& keywords = std::nullopt,
                std::optional<Money> price = std::nullopt);

    /**
     * @brief Restock the currently selected book and record the procurement expenditure ({3} `import [Quantity] [TotalCost]`)
     *
     * @param quantity Number of copies imported
     * @param total_cost Total procurement cost in cents
     */
    void import(uint64_t quantity, const Money& total_cost);

    // ==================== Log & Finance Commands ====================

    /**
     * @brief Display total income and expenditure over the most recent transactions ({7} `show finance ([Count])?`)
     *
     * @param count Number of most recent transactions to aggregate (std::nullopt to aggregate all transactions)
     */
    void show_finance(std::optional<std::size_t> count = std::nullopt);

    /**
     * @brief Generate and display a formatted financial report ({7} `report finance`)
     */
    void report_finance();

    /**
     * @brief Generate and display a formatted employee activity report ({7} `report employee`)
     */
    void report_employee();

    /**
     * @brief Display the full system operation and transaction log ({7} `log`)
     */
    void log();
};

} // namespace bookstore
