#pragma once
#include "error/error.h"
#include <fstream>
#include <ios>
#include <string>
#include <type_traits>

namespace database {
class FileManager {
private:
    std::fstream file_stream_;
    std::string file_path_;

public:
    explicit FileManager(const std::string& file_path);

    FileManager(const FileManager& other) = delete;

    /**
     * @brief 计算文件大小
     */
    std::streamoff size();

    /**
     * @brief 检查T是否是能存到数据库里面的类型
     *
     * @note  在编译器检查,用std::is_trivially_copyable_v<T>
     */
    template <class T> constexpr void checkType();

    /**
     * @brief 读取数据库offset开始的文件
     *
     * @param offset 偏移值
     */
    template <class T> T read(std::streamoff offset);

    /**
     * @brief 写入数据库offset开始的文件,只允许覆盖写入并且不允许扩大数据库长度
     *
     * @param offset 偏移值
     */
    template <class T> void write(std::streamoff offset, const T& data);

    /**
     * @brief 只允许从尾部追加
     *
     * @param offset 偏移值
     * @return 新对象的起始偏移量
     */
    template <class T> std::streamoff append(const T& data);

    /**
     * @brief 将输出缓冲区同步到底层文件系统
     */
    void flush();
};
} // namespace database

#include "database/filemanager.tpp"
