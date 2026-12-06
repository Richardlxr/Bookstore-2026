#include "error/error.h"
#include <string>

bookstore::BookStoreError::BookStoreError(const std::string&& message)
    : std::runtime_error(message), message_(message) {}

const std::string& bookstore::BookStoreError::message() const noexcept { return message_; }