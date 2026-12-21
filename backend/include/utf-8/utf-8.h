#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace utf_8 {

/**
 * @brief Check whether a Unicode code point is allowed for bookstore text fields
 *
 * @param cp Decoded Unicode code point
 * @return true if @p cp is in the allowed ASCII, Han Ideographs, or special-symbol sets
 */
bool is_valid_code_point(uint32_t cp);

/**
 * @brief Validate a 1-byte UTF-8 leading byte and extract its 7 payload bits
 *
 * @param in Raw leading byte
 * @return Extracted payload bits
 * @throws bookstore::BookStoreError if @p in does not match the 0xxxxxxx bit pattern
 */
uint8_t is_valid_one_byte(uint8_t in);

/**
 * @brief Validate a 2-byte UTF-8 leading byte and extract its 5 payload bits
 *
 * @param in Raw leading byte
 * @return Extracted payload bits
 * @throws bookstore::BookStoreError if @p in does not match the 110xxxxx bit pattern
 */
uint8_t is_valid_two_byte(uint8_t in);

/**
 * @brief Validate a 3-byte UTF-8 leading byte and extract its 4 payload bits
 *
 * @param in Raw leading byte
 * @return Extracted payload bits
 * @throws bookstore::BookStoreError if @p in does not match the 1110xxxx bit pattern
 */
uint8_t is_valid_three_byte(uint8_t in);

/**
 * @brief Validate a 4-byte UTF-8 leading byte and extract its 3 payload bits
 *
 * @param in Raw leading byte
 * @return Extracted payload bits
 * @throws bookstore::BookStoreError if @p in does not match the 11110xxx bit pattern
 */
uint8_t is_valid_four_byte(uint8_t in);

/**
 * @brief Validate a UTF-8 continuation byte and extract its 6 payload bits
 *
 * @param in Raw continuation byte
 * @return Extracted payload bits
 * @throws bookstore::BookStoreError if @p in does not match the 10xxxxxx bit pattern
 */
uint8_t is_valid_follow_byte(uint8_t in);

/**
 * @brief Decode a single UTF-8 encoded character of @p length bytes into a Unicode code point
 *
 * @param data Pointer to the first byte of the character
 * @param length Expected UTF-8 byte length (must be in [1, 4])
 * @return Decoded Unicode code point
 * @throws bookstore::BookStoreError if any byte fails UTF-8 prefix validation
 */
uint32_t decode_single_character(const char* data, std::size_t length);

/**
 * @brief Validate that every UTF-8 character in @p str decodes to an allowed code point
 *
 * @param str Candidate UTF-8 string to validate
 * @throws bookstore::BookStoreError if an invalid byte sequence or disallowed code point is found
 */
void check_string(const std::string& str);

} // namespace utf_8
