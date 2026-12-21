#include "utf-8/utf-8.h"
#include "error/error.h"
#include <bitset>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace utf_8 {

bool is_valid_code_point(uint32_t cp) {
    return (cp >= 0x0020 && cp <= 0x007E && cp != 0x0022)
           // Han Ideographs
           || (cp >= 0x3400 && cp <= 0x4DBF) || (cp >= 0x4E00 && cp <= 0x9FFF) ||
           (cp >= 0xF900 && cp <= 0xFAFF) || (cp >= 0x20000 && cp <= 0x2A6DF) ||
           (cp >= 0x2A700 && cp <= 0x2EE5F) || (cp >= 0x2F800 && cp <= 0x2FA1F) ||
           (cp >= 0x30000 && cp <= 0x3347F)
           // Special symbols
           || cp == 0x00B7  // ·
           || cp == 0x2014  // —
           || cp == 0xFF08  // （
           || cp == 0xFF09  // ）
           || cp == 0xFF1A; // ：
}

uint8_t is_valid_one_byte(uint8_t in) {
    if (!((in & 0b10000000) == 0)) {
        throw bookstore::BookStoreError("Invalid bytes");
    }
    return in & 0b01111111;
}

uint8_t is_valid_two_byte(uint8_t in) {
    if (!((in & 0b11100000) == 0b11000000)) {
        throw bookstore::BookStoreError("Invalid bytes");
    }
    return in & 0b00011111;
}

uint8_t is_valid_three_byte(uint8_t in) {
    if (!((in & 0b11110000) == 0b11100000)) {
        throw bookstore::BookStoreError("Invalid bytes");
    }
    return in & 0b00001111;
}

uint8_t is_valid_four_byte(uint8_t in) {
    if (!((in & 0b11111000) == 0b11110000)) {
        throw bookstore::BookStoreError("Invalid bytes");
    }
    return in & 0b00000111;
}

uint8_t is_valid_follow_byte(uint8_t in) {
    if (!((in & 0b11000000) == 0b10000000)) {
        throw bookstore::BookStoreError("Invalid bytes");
    }
    return in & 0b00111111;
}

uint32_t decode_single_character(const char* data, std::size_t length) {
    assert(length >= 1 && length <= 4);

    std::vector<uint8_t> bytes;
    bytes.reserve(4);

    for (std::size_t i = 0; i < length; ++i) {
        bytes.push_back(static_cast<uint8_t>(data[i]));
    }

    std::string str;

    switch (length) {
        case 1: {
            uint8_t begin = is_valid_one_byte(bytes[0]);
            str = std::bitset<8>(begin).to_string();
            str.erase(str.begin());
            break;
        }
        case 2: {
            uint8_t begin = is_valid_two_byte(bytes[0]);
            str = std::bitset<8>(begin).to_string();
            str.erase(str.begin(), str.begin() + 3);
            for (std::size_t i = 1; i < length; ++i) {
                uint8_t tmp_num = is_valid_follow_byte(bytes[i]);
                std::string temp = std::bitset<8>(tmp_num).to_string();
                temp.erase(temp.begin(), temp.begin() + 2);
                str += temp;
            }
            break;
        }
        case 3: {
            uint8_t begin = is_valid_three_byte(bytes[0]);
            str = std::bitset<8>(begin).to_string();
            str.erase(str.begin(), str.begin() + 4);
            for (std::size_t i = 1; i < length; ++i) {
                uint8_t tmp_num = is_valid_follow_byte(bytes[i]);
                std::string temp = std::bitset<8>(tmp_num).to_string();
                temp.erase(temp.begin(), temp.begin() + 2);
                str += temp;
            }
            break;
        }
        case 4: {
            uint8_t begin = is_valid_four_byte(bytes[0]);
            str = std::bitset<8>(begin).to_string();
            str.erase(str.begin(), str.begin() + 5);
            for (std::size_t i = 1; i < length; ++i) {
                uint8_t tmp_num = is_valid_follow_byte(bytes[i]);
                std::string temp = std::bitset<8>(tmp_num).to_string();
                temp.erase(temp.begin(), temp.begin() + 2);
                str += temp;
            }
            break;
        }
        default: {
        }
    }
    uint32_t final = std::stoi(str, nullptr, 2);

    switch (length) {
        case 1:
            if (final > 0x7F) {
                throw std::runtime_error("Invalid UTF-8 encoding");
            }
            break;
        case 2:
            if (final < 0x80 || final > 0x7FF) {
                throw std::runtime_error("Invalid UTF-8 encoding");
            }
            break;
        case 3:
            if (final < 0x800 || final > 0xFFFF || (final >= 0xD800 && final <= 0xDFFF)) {
                throw std::runtime_error("Invalid UTF-8 encoding");
            }
            break;
        case 4:
            if (final < 0x10000 || final > 0x10FFFF) {
                throw std::runtime_error("Invalid UTF-8 encoding");
            }
            break;
        default:
            throw std::runtime_error("Invalid UTF-8 length");
    }

    return final;
}

void check_string(const std::string& s) {

    std::size_t total_length = s.size();

    for (std::size_t i = 0; i < total_length;) {
        uint8_t byte = static_cast<uint8_t>(s[i]);
        std::size_t length = 0;

        if ((byte & 0b10000000) == 0b00000000) {
            length = 1;
        } else if ((byte & 0b11100000) == 0b11000000) {
            length = 2;
        } else if ((byte & 0b11110000) == 0b11100000) {
            length = 3;
        } else if ((byte & 0b11111000) == 0b11110000) {
            length = 4;
        } else {
            throw bookstore::BookStoreError("Invalid bytes");
        }
        if (is_valid_code_point(decode_single_character(s.c_str() + i, length))) {
            i += length;
            continue;
        } else {
            throw bookstore::BookStoreError("Invalid bytes");
        }
    }
}

} // namespace utf_8
