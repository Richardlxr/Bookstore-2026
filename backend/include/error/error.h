#pragma once

#pragma once

#include <stdexcept>
#include <string>

namespace bookstore {
/**
 * @brief 书店管理系统内部的错误类型，基于 std::runtime_error，携带一条错误描述。
 */
class BookStoreError : public std::runtime_error {
public:
    /**
     * @brief 用一条错误描述构造。
     * @param message 错误描述
     */
    explicit BookStoreError(const std::string&& message);

    /**
     * @brief 获取构造时保存的错误描述。
     * @return 错误描述的常量引用
     */
    const std::string& message() const noexcept;

private:
    std::string message_; ///< 错误描述
};

} // namespace bookstore
