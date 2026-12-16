#pragma once

#include "database/database.h"

#include <compare>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>

namespace bookstore {

enum class Privilege : std::uint8_t {
    GUEST = 0,
    CUSTOMER = 1,
    EMPLOYEE = 3,
    ADMIN = 7,
};

enum class BehaviorType : std::uint8_t {
    SU,
    LOGOUT,
    REGISTER,
    PASSWD,
    USERADD,
    DELETE,
    SELECT,
    MODIFY,
    IMPORT,
    BUY,
};

enum class Command : std::uint8_t {
    UNKNOWN = 0,
    QUIT,
    EXIT,
    SU,
    LOGOUT,
    REGISTER,
    PASSWD,
    USERADD,
    DELETE,
    SHOW,
    BUY,
    SELECT,
    MODIFY,
    IMPORT,
    LOG,
    REPORT,
};

inline const std::unordered_map<std::string, Command> COMMAND_MAP{
    {"quit", Command::QUIT},
    {"exit", Command::EXIT},
    {"su", Command::SU},
    {"logout", Command::LOGOUT},
    {"register", Command::REGISTER},
    {"passwd", Command::PASSWD},
    {"useradd", Command::USERADD},
    {"delete", Command::DELETE},
    {"show", Command::SHOW},
    {"buy", Command::BUY},
    {"select", Command::SELECT},
    {"modify", Command::MODIFY},
    {"import", Command::IMPORT},
    {"log", Command::LOG},
    {"report", Command::REPORT},
};

template <std::size_t N> class FixedStr {
private:
    static_assert(N > 0, "FixedStr capacity must be positive");

    char str_[N]{};

public:
    FixedStr() = default;

    explicit FixedStr(std::string_view s) {
        if (s.size() >= N) {
            throw std::length_error("FixedStr is too long");
        }

        if (s.find('\0') != std::string_view::npos) {
            throw std::invalid_argument("Embedded null character");
        }

        if (!s.empty()) {
            std::memcpy(str_, s.data(), s.size());
        }

        str_[s.size()] = '\0';
    }

    FixedStr(const FixedStr&) = default;

    FixedStr& operator=(const FixedStr&) = default;

    [[nodiscard]] const char* c_str() const noexcept { return str_; }

    [[nodiscard]] std::size_t size() const noexcept { return std::strlen(str_); }

    [[nodiscard]] constexpr std::size_t capacity() const noexcept { return N - 1; }

    friend bool operator==(const FixedStr& a, const FixedStr& b) noexcept {
        return std::strcmp(a.str_, b.str_) == 0;
    }

    friend std::strong_ordering operator<=>(const FixedStr& a, const FixedStr& b) noexcept {
        return std::strcmp(a.str_, b.str_) <=> 0;
    }
};

using UserId = FixedStr<31>;
using UserName = FixedStr<31>;
using Password = FixedStr<31>;
using Isbn = FixedStr<21>;
using BookName = FixedStr<241>;
using Author = FixedStr<241>;
using Keyword = FixedStr<241>;

using Money = std::int64_t;

// Account

struct AccountRecord {
    UserId user_id{};
    UserName user_name{};
    Password password{};
    Privilege privilege{Privilege::GUEST};

    bool operator==(const AccountRecord&) const noexcept = default;

    auto operator<=>(const AccountRecord&) const noexcept = default;
};

using AccountDatabase = database::DataBase<UserId, AccountRecord>;

// Book

struct BookInfo {
    Isbn isbn{};
    BookName name{};
    Author author{};

    Keyword keyword{}; // Single string containing multiple keywords

    std::uint64_t stock{0};
    Money price{0};

    bool operator==(const BookInfo&) const noexcept = default;

    auto operator<=>(const BookInfo&) const noexcept = default;
};

using BookInfoDatabase = database::DataBase<Isbn, BookInfo, 32>;

using NameIndex = database::DataBase<BookName, Isbn, 64>;

using AuthorIndex = database::DataBase<Author, Isbn, 64>;

using KeywordIndex = database::DataBase<Keyword, Isbn, 64>;

// Transaction

enum class TransactionType : std::uint8_t {
    PURCHASE,
    SALE,
};

struct TransactionInfo {
    std::uint64_t tx_id{0};

    TransactionType transaction_type{TransactionType::PURCHASE};

    Isbn book_isbn{};

    std::uint64_t quantity{0};

    Money total_amount{0};

    UserId operator_id{};

    bool operator==(const TransactionInfo&) const noexcept = default;

    auto operator<=>(const TransactionInfo&) const noexcept = default;
};

using TransactionDatabase = database::DataBase<std::uint64_t, TransactionInfo>;

// Log

struct Log {
    std::uint64_t log_id{0};

    UserId operator_id{};

    Privilege operator_privilege{Privilege::GUEST};

    BehaviorType behavior_type{BehaviorType::SU};

    std::optional<UserId> user_id{std::nullopt};

    std::optional<Isbn> isbn{std::nullopt};

    bool operator==(const Log&) const noexcept = default;

    auto operator<=>(const Log&) const noexcept = default;
};

using LogDatabase = database::DataBase<std::uint64_t, Log>;

struct Session {
    UserId user_id;
    Isbn isbn;
    Privilege privilege;
};

struct Summary {};

// Compile-time checks

static_assert(std::is_trivially_copyable_v<UserId>);
static_assert(std::is_trivially_copyable_v<Password>);
static_assert(std::is_trivially_copyable_v<Isbn>);
static_assert(std::is_trivially_copyable_v<BookName>);
static_assert(std::is_trivially_copyable_v<Author>);
static_assert(std::is_trivially_copyable_v<Keyword>);

static_assert(std::is_trivially_copyable_v<AccountRecord>);
static_assert(std::is_trivially_copyable_v<BookInfo>);
static_assert(std::is_trivially_copyable_v<TransactionInfo>);
static_assert(std::is_trivially_copyable_v<Log>);

} // namespace bookstore