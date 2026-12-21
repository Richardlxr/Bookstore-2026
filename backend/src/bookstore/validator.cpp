
#include "bookstore/validator.h"
#include "error/error.h"
#include "utf-8/utf-8.h"
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>

namespace bookstore::validator {

// ==================== Helpers ====================

bool have_no_extra_args(std::istringstream& ss) {
    ss >> std::ws;
    return ss.eof();
}

bool is_visible_ascii(char c) noexcept { return c >= 0x21 && c <= 0x7E; }

bool is_digit(char c) noexcept { return c >= '0' && c <= '9'; }

bool is_account_char(char c) noexcept {
    return is_digit(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

bool is_book_text_char(char c) noexcept { return is_visible_ascii(c) && c != '"'; }

bool is_valid_account_text(std::string_view s) noexcept {
    if (s.empty() || s.size() > 30) {
        return false;
    }

    for (char c : s) {
        if (!is_account_char(c)) {
            return false;
        }
    }

    return true;
}

bool is_valid_book_text(std::string_view s) noexcept {
    if (s.empty() || s.size() > 60ULL * 4) {
        return false;
    }

    if (s.find('\0') != std::string_view::npos || s.find(' ') != std::string_view::npos) {
        return false;
    }

    try {
        utf_8::check_string(std::string(s));
    } catch (...) {
        return false;
    }

    std::size_t count = 0;

    for (unsigned char c : s) {
        if ((c & 0xC0) != 0x80) {
            ++count;
        }
    }

    return count <= 60;
}

bool is_valid_decimal_integer(std::string_view s) noexcept {
    if (s.empty()) {
        return false;
    }

    // Reject redundant leading zeros.
    if (s.size() > 1 && s.front() == '0') {
        return false;
    }

    for (char c : s) {
        if (!is_digit(c)) {
            return false;
        }
    }

    return true;
}

std::int32_t parse_nonnegative_integer(std::string_view s) {
    if (s.size() > 10 || !is_valid_decimal_integer(s)) {
        throw bookstore::BookStoreError("Invalid nonnegative integer");
    }

    std::int32_t ret = 0;

    auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), ret);

    if (ec != std::errc{} || ptr != s.data() + s.size()) {
        throw bookstore::BookStoreError("Invalid nonnegative integer");
    }

    return ret;
}

std::int64_t parse_nonnegative_money(std::string_view s) {
    constexpr std::int64_t MAX_VALUE = std::numeric_limits<std::int64_t>::max();

    if (s.empty() || s.size() > 13) {
        throw bookstore::BookStoreError("Invalid nonnegative money");
    }

    const std::size_t dot = s.find('.');

    const std::string_view integer_part = s.substr(0, dot);

    if (!is_valid_decimal_integer(integer_part)) {
        throw bookstore::BookStoreError("Invalid nonnegative money");
    }

    std::int64_t integer = 0;

    auto [ptr, ec] =
        std::from_chars(integer_part.data(), integer_part.data() + integer_part.size(), integer);

    if (ec != std::errc{} || ptr != integer_part.data() + integer_part.size()) {
        throw bookstore::BookStoreError("Invalid nonnegative money");
    }

    std::int64_t fraction = 0;

    if (dot != std::string_view::npos) {
        const std::string_view fractional_part = s.substr(dot + 1);

        if (fractional_part.empty() || fractional_part.size() > 2) {
            throw bookstore::BookStoreError("Invalid nonnegative money");
        }

        for (char c : fractional_part) {
            if (!is_digit(c)) {
                throw bookstore::BookStoreError("Invalid nonnegative money");
            }
        }

        fraction = (fractional_part[0] - '0') * 10LL;

        if (fractional_part.size() == 2) {
            fraction += fractional_part[1] - '0';
        }
    }

    if (integer > (MAX_VALUE - fraction) / 100) {
        throw bookstore::BookStoreError("Invalid nonnegative money");
    }

    return integer * 100 + fraction;
}

// ==================== Line ====================

bool is_valid_line(std::string_view line) noexcept {
    for (unsigned char c : line) {
        if (c < 0x20 || c == 0x7F) {
            return false;
        }
    }

    return true;
}

// ==================== Account ====================

bool is_valid_user_id(std::string_view s) noexcept { return is_valid_account_text(s); }

bool is_valid_password(std::string_view s) noexcept { return is_valid_account_text(s); }

bool is_valid_username(std::string_view s) noexcept {
    if (s.empty() || s.size() > 30) {
        return false;
    }

    for (char c : s) {
        if (!is_visible_ascii(c)) {
            return false;
        }
    }

    return true;
}

bool is_valid_privilege(std::string_view s) noexcept {
    if (s.size() != 1) {
        return false;
    }

    return s[0] == '1' || s[0] == '3' || s[0] == '7';
}

// ==================== Book ====================

bool is_valid_isbn(std::string_view s) noexcept {
    if (s.empty() || s.size() > 20) {
        return false;
    }

    for (char c : s) {
        if (!is_visible_ascii(c)) {
            return false;
        }
    }

    return true;
}

bool is_valid_book_name(std::string_view s) noexcept { return is_valid_book_text(s); }

bool is_valid_author(std::string_view s) noexcept { return is_valid_book_text(s); }

bool is_valid_keyword(std::string_view s) noexcept {
    if (!is_valid_book_text(s)) {
        return false;
    }

    return s.find('|') == std::string_view::npos;
}

bool is_valid_keywords(std::string_view s) noexcept {
    if (!is_valid_book_text(s)) {
        return false;
    }

    constexpr std::size_t MAX_KEYWORD_COUNT = 30;

    std::array<std::string_view, MAX_KEYWORD_COUNT> seen{};

    std::size_t count = 0;
    std::size_t begin = 0;

    while (true) {
        const std::size_t end = s.find('|', begin);

        const std::string_view keyword =
            s.substr(begin, end == std::string_view::npos ? std::string_view::npos : end - begin);

        if (keyword.empty() || count >= MAX_KEYWORD_COUNT) {
            return false;
        }

        for (std::size_t i = 0; i < count; ++i) {
            if (seen[i] == keyword) {
                return false;
            }
        }

        seen[count++] = keyword;

        if (end == std::string_view::npos) {
            break;
        }

        begin = end + 1;
    }

    return true;
}

// ==================== Integer ====================

std::int32_t parse_quantity(std::string_view s) {
    const std::int32_t ret = parse_nonnegative_integer(s);

    if (ret == 0) {
        throw bookstore::BookStoreError("Invalid quantity");
    }

    return ret;
}

std::int32_t parse_count(std::string_view s) { return parse_nonnegative_integer(s); }

// ==================== Finance ====================

std::int64_t parse_price(std::string_view s) { return parse_nonnegative_money(s); }

std::int64_t parse_total_cost(std::string_view s) {
    const std::int64_t ret = parse_nonnegative_money(s);

    if (ret == 0) {
        throw bookstore::BookStoreError("Invalid total cost");
    }

    return ret;
}

} // namespace bookstore::validator
