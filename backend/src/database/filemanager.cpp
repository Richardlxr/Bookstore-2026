#include "database/filemanager.h"

#include <filesystem>

namespace database {

FileManager::FileManager(const std::string& file_path) : file_path_(file_path) {
    std::filesystem::path path(file_path_);

    if (!std::filesystem::exists(path)) {
        if (path.has_parent_path()) {
            std::filesystem::create_directories(path.parent_path());
        }

        std::ofstream create(file_path_, std::ios::binary);
        if (!create) {
            throw bookstore::BookStoreError("File doesn't exist and creation failed");
        }
    }

    file_stream_.open(file_path_, std::ios::in | std::ios::out | std::ios::binary);

    if (!file_stream_) {
        throw bookstore::BookStoreError("Failed to open file");
    }
}

std::streamoff FileManager::size() {
    file_stream_.seekg(0, std::ios::end); // end 指向最后一个字节之后的位置
    if (!file_stream_) {
        throw bookstore::BookStoreError("File seek failed");
    }
    auto end_offset = file_stream_.tellg();
    if (end_offset == std::streampos(-1)) {
        throw bookstore::BookStoreError("Cannot get file size");
    }
    return end_offset;
}

void FileManager::flush() {
    file_stream_.flush();

    if (!file_stream_) {
        throw bookstore::BookStoreError("File flush failed");
    }
}

std::streamoff FileManager::file_end() {
    file_stream_.seekp(0, std::ios::end);
    if (!file_stream_) {
        throw bookstore::BookStoreError("File seek failed");
    }
    auto ret = file_stream_.tellp();
    return ret;
}

} // namespace database
