#pragma once
#include <fstream>
#include <ios>
#include <string>

namespace database {

/**
 * @brief RAII binary file I/O wrapper for fixed-layout trivially copyable records
 */
class FileManager {
private:
    std::fstream file_stream_;
    std::string file_path_;

public:
    /**
     * @brief Open an existing binary file or create it (along with parent directories)
     *
     * @param file_path Path to the backing file
     * @throws bookstore::BookStoreError if file creation or opening fails
     */
    explicit FileManager(const std::string& file_path);

    FileManager(const FileManager& other) = delete;
    FileManager(const FileManager&& other) = delete;
    FileManager& operator=(const FileManager& other) = delete;
    FileManager& operator=(const FileManager&& other) = delete;
    ~FileManager() = default;

    /**
     * @brief Query the current file size in bytes
     *
     * @return File size as std::streamoff
     */
    std::streamoff size();

    /**
     * @brief Compile-time check that T is safe for raw binary serialization
     *
     * @tparam T Record type (must satisfy std::is_trivially_copyable_v<T>)
     */
    template <class T> constexpr void check_type();

    /**
     * @brief Read a record of type T starting at the given byte offset
     *
     * @tparam T Trivially copyable record type
     * @param offset Byte offset from the beginning of the file
     * @return Deserialized record of type T
     */
    template <class T> T read(std::streamoff offset);

    /**
     * @brief Overwrite an existing record of type T at the given byte offset
     *
     * @note Only allows overwriting within the current file size; does not extend the file.
     *
     * @tparam T Trivially copyable record type
     * @param offset Byte offset from the beginning of the file
     * @param data Record value to write
     */
    template <class T> void write(std::streamoff offset, const T& data);

    /**
     * @brief Append a record of type T to the end of the file
     *
     * @tparam T Trivially copyable record type
     * @param data Record value to append
     * @return Starting byte offset of the newly appended record
     */
    template <class T> std::streamoff append(const T& data);

    /**
     * @brief Flush buffered output to the underlying filesystem
     */
    void flush();

    /**
     * @brief Query the byte offset at the end of the underlying file
     *
     * @return End-of-file byte offset as std::streamoff
     * @throws bookstore::BookStoreError if seeking to the end fails
     */
    std::streamoff file_end();
};
} // namespace database

#include "database/filemanager.tpp"
