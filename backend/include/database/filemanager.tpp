#pragma once
#include "database/filemanager.h"
#include "error/error.h"
#include <cstddef>

namespace database {

template <class T> constexpr void FileManager::check_type() {
    static_assert(std::is_trivially_copyable_v<T>,
                  "The objects's value must be expressed by bytes in memory");
}

template <class T> T FileManager::read(std::streamoff offset) {
    check_type<T>();

    if (offset < 0) {
        throw bookstore::BookStoreError("offset < 0");
    }

    file_stream_.seekg(offset, std::ios::beg); // 从头开始算偏移量
    if (!file_stream_) {
        throw bookstore::BookStoreError("File seek failed");
    }
    T ret{};
    file_stream_.read(reinterpret_cast<char*>(&ret), sizeof(T));

    if (!file_stream_) {
        throw bookstore::BookStoreError("File read failed");
    }

    return ret;
}

template <class T> void FileManager::write(std::streamoff offset, const T& data) {
    check_type<T>();
    if (offset < 0) {
        throw bookstore::BookStoreError("offset < 0");
    }

    if (offset + static_cast<std::streamoff>(sizeof(T)) > size()) {
        throw bookstore::BookStoreError("This would expand the file_size,you should use append");
    }

    file_stream_.seekp(offset, std::ios::beg);

    if (!file_stream_) {
        throw bookstore::BookStoreError("File seek failed");
    }

    file_stream_.write(reinterpret_cast<const char*>(&data), sizeof(T));

    if (!file_stream_) {
        throw bookstore::BookStoreError("File write failed");
    }
}

template <class T> std::streamoff FileManager::append(const T& data) {
    check_type<T>();

    file_stream_.seekp(0, std::ios::end);

    if (!file_stream_) {
        throw bookstore::BookStoreError("File seek failed");
    }
    auto ret = file_stream_.tellp();
    file_stream_.write(reinterpret_cast<const char*>(&data), sizeof(data));
    if (!file_stream_) {
        throw bookstore::BookStoreError("File write failed");
    }
    return ret;
}

} // namespace database
