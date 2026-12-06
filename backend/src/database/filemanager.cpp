#include "database/filemanager.h"

#include <filesystem>

namespace database {

FileManager::FileManager(std::string file_path) : file_path_(file_path) {
    if (!std::filesystem::exists(file_path_)) {
        std::ofstream create(file_path_, std::ios::binary);
        if (!create) {
            throw bookstore::BookStoreError("File doesn't exist and creation failed");
        }
    }
    file_stream_.open(file_path_, std::ios::in | std::ios::out | std::ios::binary);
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

} // namespace database
