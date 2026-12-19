#pragma once

#include "database/database.h"

#include <compare>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <vector>

namespace bookstore {

/**
 * @brief User privilege levels defined by the bookstore specification
 */
enum class Privilege : std::uint8_t {
    GUEST = 0,
    CUSTOMER = 1,
    EMPLOYEE = 3,
    ADMIN = 7,
};

/**
 * @brief Auditable operation types recorded in system logs
 */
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

/**
 * @brief Recognized CLI command tokens
 */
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

/// Lookup table mapping CLI command keywords to Command enum values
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

/**
 * @brief Fixed-capacity, null-terminated, trivially copyable string for disk serialization
 *
 * @tparam N Buffer size in bytes including the terminating null byte (max string length is N - 1)
 */
template <std::size_t N> class FixedStr {
private:
    static_assert(N > 0, "FixedStr capacity must be positive");

    char str_[N]{};

public:
    /**
     * @brief Default-construct an empty FixedStr
     */
    FixedStr() = default;

    /**
     * @brief Construct a FixedStr from a string view
     *
     * @param s Source string view (length must be < N and contain no embedded '\0')
     * @throws std::length_error if s.size() >= N
     * @throws std::invalid_argument if s contains an embedded null character
     */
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

    /**
     * @brief Return a pointer to the null-terminated character buffer
     *
     * @return Pointer to the internal C-string
     */
    [[nodiscard]] const char* c_str() const noexcept { return str_; }

    /**
     * @brief Return the current string length in bytes excluding the null terminator
     *
     * @return Length of the stored string
     */
    [[nodiscard]] std::size_t size() const noexcept { return std::strlen(str_); }

    /**
     * @brief Return the maximum number of characters storable excluding the null terminator
     *
     * @return N - 1
     */
    [[nodiscard]] constexpr std::size_t capacity() const noexcept { return N - 1; }

    friend bool operator==(const FixedStr& a, const FixedStr& b) noexcept {
        return std::strcmp(a.str_, b.str_) == 0;
    }

    friend std::strong_ordering operator<=>(const FixedStr& a, const FixedStr& b) noexcept {
        return std::strcmp(a.str_, b.str_) <=> 0;
    }
    friend std::ostream& operator<<(std::ostream& os, const FixedStr& s) { return os << s.str_; }
};

using UserId = FixedStr<31>;
using UserName = FixedStr<31>;
using Password = FixedStr<31>;
using Isbn = FixedStr<21>;
using BookName = FixedStr<241>;
using Author = FixedStr<241>;
using Keyword = FixedStr<241>;
using Keywords = FixedStr<241>;

/**
 * @brief Split a `|`-delimited Keywords string into individual Keyword tokens preserving order
 *
 * @param keywords Source `|`-delimited keyword string
 * @return Vector of individual keywords in original order
 */
inline std::vector<Keyword> split_keywords(const Keywords& keywords) {
    std::vector<Keyword> result{};
    std::string_view sv(keywords.c_str());

    while (!sv.empty()) {
        auto pos = sv.find('|');

        result.emplace_back(sv.substr(0, pos));

        if (pos == std::string_view::npos) {
            break;
        }

        sv.remove_prefix(pos + 1);
    }

    return result;
}

/// Fixed-point monetary amount stored in integer cents (0.01 currency units)
using Money = std::int64_t;

/**
 * @brief Format a monetary amount in integer cents as a fixed two-decimal string
 *
 * @param cents Monetary amount in cents (0.01 currency units)
 * @return Formatted decimal string with two fractional digits (e.g., "12.34")
 */
inline std::string format_money(std::int64_t cents) {
    const bool negative = cents < 0;
    const std::uint64_t abs_cents = negative ? (static_cast<std::uint64_t>(-(cents + 1)) + 1U)
                                             : static_cast<std::uint64_t>(cents);
    const auto integer = abs_cents / 100U;
    const auto fraction = abs_cents % 100U;

    return (negative ? "-" : "") + std::to_string(integer) + "." + (fraction < 10U ? "0" : "") +
           std::to_string(fraction);
}
// Account

/**
 * @brief Persistent user account record stored in AccountDatabase
 */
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

/**
 * @brief Persistent book record stored in BookInfoDatabase
 */
struct BookInfo {
    Isbn isbn{};
    BookName name{};
    Author author{};

    Keywords keywords{}; // Single string containing multiple keywords

    std::uint64_t stock{0};
    Money price{0};

    bool operator==(const BookInfo&) const noexcept = default;

    auto operator<=>(const BookInfo&) const noexcept = default;
};

using BookInfoDatabase = database::DataBase<Isbn, BookInfo, 32>;

using NameIndex = database::DataBase<BookName, Isbn, 64>;

using AuthorIndex = database::DataBase<Author, Isbn, 64>;

using KeywordIndex = database::DataBase<Keyword, Isbn, 64>;

// Log

/**
 * @brief Persistent system operation log entry stored in LogDatabase
 */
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

/**
 * @brief Single login frame stored in SessionContext
 */
struct Session {
    UserId user_id{};
    std::optional<Isbn> isbn{std::nullopt};
    Privilege privilege{Privilege::GUEST};
};

/**
 * @brief Persistent financial transaction record stored in FinanceDatabase
 */
struct FinanceLog {
    std::size_t id{0};
    Money money{0};
    bool is_income{false};

    UserId operator_id{};
    Isbn isbn{};
    std::uint64_t quantity{0};

    bool operator==(const FinanceLog&) const noexcept = default;

    auto operator<=>(const FinanceLog&) const noexcept = default;
};

using FinanceDatabase = database::DataBase<std::size_t, FinanceLog>;

/**
 * @brief Structured financial report derived from FinanceDatabase
 */
struct FinanceReport {
    Money total_income{0};
    Money total_cost{0};
    Money net_profit{0};

    std::uint64_t total_record_count{0};
    std::vector<FinanceLog> finance_logs{};

    bool operator==(const FinanceReport&) const noexcept = default;
};

/**
 * @brief Aggregated activity log for a single employee grouped by operator_id
 */
struct EmployeeActivity {
    UserId operator_id{};
    std::uint64_t operation_count{0};
    std::vector<Log> operations{};

    bool operator==(const EmployeeActivity&) const noexcept = default;
};

/**
 * @brief Structured employee activity report derived from LogDatabase
 */
struct EmployeeReport {
    std::uint64_t total_operation_count{0};
    std::vector<EmployeeActivity> employees{};

    bool operator==(const EmployeeReport&) const noexcept = default;
};

/**
 * @brief Full ordered system audit log spanning both LogDatabase and FinanceDatabase
 */
struct SystemLog {
    std::vector<Log> operation_logs{};
    std::vector<FinanceLog> finance_logs{};

    bool operator==(const SystemLog&) const noexcept = default;
};

// Compile-time checks

static_assert(std::is_trivially_copyable_v<UserId>);
static_assert(std::is_trivially_copyable_v<Password>);
static_assert(std::is_trivially_copyable_v<Isbn>);
static_assert(std::is_trivially_copyable_v<BookName>);
static_assert(std::is_trivially_copyable_v<Author>);
static_assert(std::is_trivially_copyable_v<Keyword>);
static_assert(std::is_trivially_copyable_v<Keywords>);

static_assert(std::is_trivially_copyable_v<AccountRecord>);
static_assert(std::is_trivially_copyable_v<BookInfo>);
static_assert(std::is_trivially_copyable_v<Log>);
static_assert(std::is_trivially_copyable_v<FinanceLog>);

} // namespace bookstore