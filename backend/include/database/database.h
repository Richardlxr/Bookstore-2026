#pragma once
#include "blocklist.h"
#include <cstddef>
#include <string>
#include <vector>

namespace database {

/**
 * @brief High-level key-value database wrapper over BlockList
 *
 * Accepts a single logical path prefix and automatically derives the underlying
 * `.metadata` and `.data` file paths.
 *
 * @tparam KEY Key type
 * @tparam VALUE Value type
 * @tparam CAPACITY Maximum number of entries per block (must be >= 4)
 */
template <class KEY, class VALUE, std::size_t CAPACITY = 128> class DataBase {
private:
    std::string logic_data_path_;
    std::string metadata_path_;
    std::string data_path_;

    BlockList<KEY, VALUE, CAPACITY> blocklist_;

    static constexpr bool IS_CHAR_ARRAY =
        std::is_array_v<KEY> && std::is_same_v<std::remove_extent_t<KEY>, char>;
    using FindKey = std::conditional_t<IS_CHAR_ARRAY, const char*, const KEY&>;

public:
    using Iterator =
        typename BlockList<KEY, VALUE, CAPACITY>::Iterator; ///< Forwarded BlockList iterator type

    /**
     * @brief Open or initialize a database from a logical path prefix
     *
     * @param logic_database_path Base path prefix used to derive `.metadata` and `.data` files
     */
    explicit DataBase(const std::string& logic_database_path);

    /**
     * @brief Return the total number of entries stored in the database
     *
     * @return Total number of stored entries
     */
    std::size_t size();

    /**
     * @brief Insert a key-value entry into the database
     *
     * @param val Entry to insert
     */
    void insert(const Data<KEY, VALUE>& val);

    /**
     * @brief Remove a key-value entry from the database
     *
     * @param val Entry to remove
     */
    void erase(const Data<KEY, VALUE>& val);

    /**
     * @brief Find all values associated with the given key in ascending order
     *
     * @param key Key to query (null-terminated C-string when KEY is a char array)
     * @return Sorted list of matching values (empty if key does not exist)
     */
    std::vector<VALUE> find(FindKey key);

    /**
     * @brief Replace an existing entry with a new entry, or insert if absent
     *
     * @param old_val Existing entry to replace
     * @param new_val New entry to store
     */
    void modify(const Data<KEY, VALUE>& old_val, const Data<KEY, VALUE>& new_val);

    /**
     * @brief Return an iterator to the first entry in ascending (key, value) order
     *
     * @return Iterator pointing to the beginning (equals end() if empty)
     */
    Iterator begin();

    /**
     * @brief Return a past-the-end iterator for this database
     *
     * @return Past-the-end iterator
     */
    Iterator end();
};
} // namespace database

#include "database.tpp"