#pragma once

#include <cstdint>
#include <string_view>

namespace bookstore::validator {

/**
 * @brief Check that no non-whitespace trailing tokens remain in an input string stream
 *
 * @param ss Input string stream positioned after the last expected argument
 * @return true if only whitespace remains before EOF, false otherwise
 */
bool have_no_extra_args(std::istringstream& ss);

// ==================== Line ====================

/**
 * @brief Validate that an input line contains only printable ASCII characters ([0x20, 0x7E])
 *
 * @param line Input line with any trailing '\r' already stripped
 * @return true if every character is printable ASCII (including space), false otherwise
 */
bool is_valid_line(std::string_view line) noexcept;

// ==================== Account ====================

/**
 * @brief Validate an account user ID (1-30 chars of ASCII letters, digits, or '_')
 *
 * @param s Candidate user ID string
 * @return true if valid, false otherwise
 */
bool is_valid_user_id(std::string_view s) noexcept;

/**
 * @brief Validate an account password (1-30 chars of ASCII letters, digits, or '_')
 *
 * @param s Candidate password string
 * @return true if valid, false otherwise
 */
bool is_valid_password(std::string_view s) noexcept;

/**
 * @brief Validate a display username (1-30 visible ASCII characters [0x21, 0x7E])
 *
 * @param s Candidate username string
 * @return true if valid, false otherwise
 */
bool is_valid_username(std::string_view s) noexcept;

/**
 * @brief Validate a privilege token ("1", "3", or "7")
 *
 * @param s Candidate privilege string
 * @return true if valid, false otherwise
 */
bool is_valid_privilege(std::string_view s) noexcept;

// ==================== Book ====================

/**
 * @brief Validate a book ISBN (1-20 visible ASCII characters [0x21, 0x7E])
 *
 * @param s Candidate ISBN string
 * @return true if valid, false otherwise
 */
bool is_valid_isbn(std::string_view s) noexcept;

/**
 * @brief Validate a book name (1-60 visible ASCII characters excluding '"')
 *
 * @param s Candidate book name string
 * @return true if valid, false otherwise
 */
bool is_valid_book_name(std::string_view s) noexcept;

/**
 * @brief Validate a book author name (1-60 visible ASCII characters excluding '"')
 *
 * @param s Candidate author string
 * @return true if valid, false otherwise
 */
bool is_valid_author(std::string_view s) noexcept;

/**
 * @brief Validate a single book keyword (1-60 visible ASCII characters excluding '"' and '|')
 *
 * @param s Candidate single keyword string
 * @return true if valid, false otherwise
 */
bool is_valid_keyword(std::string_view s) noexcept;

/**
 * @brief Validate a `|`-delimited keyword list (1-60 chars, no '"', no empty or duplicate segments)
 *
 * @param s Candidate keyword list string
 * @return true if valid, false otherwise
 */
bool is_valid_keywords(std::string_view s) noexcept;

// ==================== Integer ====================

/**
 * @brief Parse a strictly positive 32-bit decimal quantity (length <= 10, no redundant leading zeros)
 *
 * @param s Candidate quantity string
 * @return Parsed positive quantity value
 * @throws bookstore::BookStoreError if the string is malformed, zero, or overflows int32_t
 */
std::int32_t parse_quantity(std::string_view s);

/**
 * @brief Parse a non-negative 32-bit decimal transaction count (length <= 10, no redundant leading zeros)
 *
 * @param s Candidate count string
 * @return Parsed non-negative count value
 * @throws bookstore::BookStoreError if the string is malformed or overflows int32_t
 */
std::int32_t parse_count(std::string_view s);

// ==================== Finance ====================

/**
 * @brief Parse a non-negative book price into integer cents (length <= 13, 0-2 decimal places)
 *
 * @param s Candidate price string
 * @return Parsed price in cents (0.01 currency units)
 * @throws bookstore::BookStoreError if the string is malformed or overflows int64_t
 */
std::int64_t parse_price(std::string_view s);

/**
 * @brief Parse a strictly positive procurement total cost into integer cents (length <= 13, 0-2 decimal places)
 *
 * @param s Candidate total cost string
 * @return Parsed positive cost in cents (0.01 currency units)
 * @throws bookstore::BookStoreError if the string is malformed, zero, or overflows int64_t
 */
std::int64_t parse_total_cost(std::string_view s);

} // namespace bookstore::validator