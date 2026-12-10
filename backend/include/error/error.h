#pragma once

#include <stdexcept>
#include <string>

namespace bookstore {
/**
 * @brief Internal bookstore exception carrying an error description message
 */
class BookStoreError : public std::runtime_error {
public:
    /**
     * @brief Construct a BookStoreError with an error description
     *
     * @param message Error description
     */
    explicit BookStoreError(const std::string& message);

    /**
     * @brief Get the stored error description
     *
     * @return Constant reference to the error message
     */
    const std::string& message() const noexcept;

private:
    std::string message_; ///< Error description
};

} // namespace bookstore
