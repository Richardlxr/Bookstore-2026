#pragma once

#include <cstdint>
#include <string_view>

namespace bookstore::validator {
bool have_no_extra_args(std::istringstream& ss);
// ==================== Line ====================

bool is_valid_line(std::string_view line) noexcept;

// ==================== Account ====================

bool is_valid_user_id(std::string_view s) noexcept;
bool is_valid_password(std::string_view s) noexcept;
bool is_valid_username(std::string_view s) noexcept;
bool is_valid_privilege(std::string_view s) noexcept;

// ==================== Book ====================

bool is_valid_isbn(std::string_view s) noexcept;
bool is_valid_book_name(std::string_view s) noexcept;
bool is_valid_author(std::string_view s) noexcept;
bool is_valid_keyword(std::string_view s) noexcept;
bool is_valid_keywords(std::string_view s) noexcept;

// ==================== Integer ====================

std::int32_t parse_quantity(std::string_view s);
std::int32_t parse_count(std::string_view s);

// ==================== Finance ====================

std::int64_t parse_price(std::string_view s);
std::int64_t parse_total_cost(std::string_view s);

} // namespace bookstore::validator