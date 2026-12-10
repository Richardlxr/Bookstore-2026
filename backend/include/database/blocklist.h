#pragma once
#include "error/error.h"
#include "filemanager.h"
#include <array>
#include <cassert>
#include <cstddef>
#include <cstring>
#include <ios>
#include <string>
#include <type_traits>
#include <vector>

namespace database {

class BlockListTestPeer;

/**
 * @brief Key-value entry stored in BlockList, ordered lexicographically by (key, value)
 *
 * @tparam KEY Key type
 * @tparam VALUE Value type
 */
template <class KEY, class VALUE> struct Data {
    KEY key;
    VALUE value;

private:
    template <class T> static int compare(const T& a, const T& b) {
        if constexpr (std::is_array_v<T> && std::is_same_v<std::remove_extent_t<T>, char>) {
            return std::strcmp(a, b);
        } else {
            if (a < b)
                return -1;
            if (b < a)
                return 1;
            return 0;
        }
    }

    static constexpr bool is_char_array =
        std::is_array_v<KEY> && std::is_same_v<std::remove_extent_t<KEY>, char>;

    using KeyParam = std::conditional_t<is_char_array, const char*, const KEY&>;

public:
    static int compare_key(const KEY& a, const KEY& b) { return compare(a, b); }

    static int compare_value(const VALUE& a, const VALUE& b) { return compare(a, b); }

    friend inline bool operator<(const Data& data1, const Data& data2) {
        int cmp = compare_key(data1.key, data2.key);

        if (cmp != 0) {
            return cmp < 0;
        }

        return compare_value(data1.value, data2.value) < 0;
    }

    friend inline bool operator==(const Data& data1, const Data& data2) {
        return compare_key(data1.key, data2.key) == 0 &&
               compare_value(data1.value, data2.value) == 0;
    }

    friend inline bool operator>(const Data& data1, const Data& data2) { return data2 < data1; }

    Data() : key{}, value{} {}

    Data(KeyParam k, const VALUE& v) : key{}, value(v) {
        if constexpr (is_char_array) {
            if (std::strlen(k) >= std::extent_v<KEY>) {
                throw std::length_error("Key is too long");
            }
            std::strcpy(key, k);
        } else {
            key = k;
        }
    }
};

/**
 * @brief Disk-backed unrolled linked list supporting multi-value keys
 *
 * @note Core invariants:
 * - Intra-block ordering: the valid entries `[0, size)` inside each block are always kept
 *   sorted in ascending `(key, value)` order (so the maximum entry is at index `size - 1`).
 * - Inter-block ordering: logical directory entries in `metadata_` remain sorted in ascending
 *   order, while physical block offsets in the data file are decoupled from logical order.
 *
 * @tparam KEY Key type
 * @tparam VALUE Value type
 * @tparam Capacity Maximum number of entries per block (must be >= 4)
 */
template <class KEY, class VALUE, std::size_t Capacity = 128> class BlockList {
    static_assert(Capacity >= 4, "Capacity is too small");
    static_assert(std::is_trivially_copyable_v<Data<KEY, VALUE>>);

private:
    static constexpr std::size_t MERGE_THRESHOLD = Capacity / 4;
    static constexpr std::size_t MERGE_LIMIT = Capacity * 3 / 4;

    /**
     * @brief In-memory directory entry describing a single block on disk
     */
    struct MetaData {
        std::streamoff offset;
        std::size_t size;
        Data<KEY, VALUE> max_data;
    };

    using Block = std::array<Data<KEY, VALUE>, Capacity>;

    static constexpr std::size_t metadata_size_ = sizeof(MetaData);
    static constexpr std::size_t block_size_ = sizeof(Block);
    static constexpr std::size_t data_size = sizeof(Data<KEY, VALUE>);

    std::vector<MetaData> metadata_;
    std::size_t block_count_;

    std::string metadata_path_;
    std::string data_path_;

    FileManager metadata_manager_;
    FileManager data_manager_;

    bool dirty_metadata_ = false;

    /**
     * @brief Load block metadata from the metadata file into memory
     */
    void read_meta_data();

    /**
     * @brief Write in-memory block metadata back to the metadata file
     */
    void set_meta_data();

    /**
     * @brief Binary search metadata_ to locate the target block index for a given entry
     *
     * @param val Entry to locate
     * @return Index of the target block in metadata_
     */
    inline std::size_t find_target_metadata(const Data<KEY, VALUE>& val) const {
        std::size_t left = 0;
        std::size_t right = block_count_ - 1;

        while (left < right) {
            std::size_t mid = left + (right - left) / 2;
            const MetaData& it = metadata_[mid];

            if (it.max_data < val) {
                left = mid + 1;
            } else {
                right = mid;
            }
        }
        return right;
    }

    /**
     * @brief Binary search within a sorted block to find the insertion index for a given entry
     *
     * @param data Block buffer containing sorted entries
     * @param size Number of valid entries in the search range
     * @param val Entry to insert
     * @return Insertion index within the block
     * @throws bookstore::BookStoreError if an identical entry already exists
     */
    inline std::size_t
    find_insert_pos_in_block(const Block& data, std::size_t size, const Data<KEY, VALUE>& val) {
        assert(size > 0 && size <= Capacity);

        std::size_t left_ = 0;
        std::size_t right_ = size - 1;

        while (left_ < right_) {
            std::size_t mid_ = left_ + (right_ - left_) / 2;
            const Data<KEY, VALUE>& mid_data = data[mid_];

            if (mid_data < val) {
                left_ = mid_ + 1;
            } else if (mid_data == val) {
                throw bookstore::BookStoreError("Same data already exists.");
            } else {
                right_ = mid_;
            }
        }

        if (data[left_] == val) {
            throw bookstore::BookStoreError("Same data already exists.");
        }

        return data[left_] < val ? left_ + 1 : left_;
    }

public:
    /**
     * @brief Construct a BlockList backed by metadata and data files
     *
     * @param metadata_path Path to the metadata file
     * @param data_path Path to the block data file
     */
    BlockList(const std::string& metadata_path, const std::string& data_path);

    BlockList(const BlockList& other) = delete;
    BlockList& operator=(const BlockList& other) = delete;

    /**
     * @brief Flush pending in-memory metadata changes to disk
     */
    void flush();

    /**
     * @brief Merge two adjacent blocks
     *
     * @param left Index of the left block in metadata_
     * @param right Index of the right block in metadata_
     */
    void Merge(std::size_t left, std::size_t right);

    /**
     * @brief Split an oversized block into two blocks
     *
     * @param target Index of the target block in metadata_
     */
    void Split(std::size_t target);

    /**
     * @brief Insert a key-value entry into the block list
     *
     * @param val Entry to insert
     */
    void Insert(const Data<KEY, VALUE>& val);

    /**
     * @brief Remove a key-value entry from the block list
     *
     * @param val Entry to remove
     */
    void Erase(const Data<KEY, VALUE>& val);

    /**
     * @brief Check whether a key-value entry exists in the block list
     *
     * @param val Entry to look up
     * @return true if the entry exists, false otherwise
     */
    bool Exist(const Data<KEY, VALUE>& val);

    /**
     * @brief Find all values associated with the given key
     *
     * @param key Key to query
     * @return All matching values ordered by value
     */
    std::vector<VALUE> Find(const KEY& key);

    /**
     * @brief Insert if exists,else modify
     *
     * @param old_val Value to find
     * @param new_val Value to insert or modify
     */
    void Modify(const Data<KEY, VALUE>& old_val, const Data<KEY, VALUE>& new_val);

    /**
     * @brief Destroy the BlockList and persist pending metadata changes
     */
    ~BlockList();

    friend class BlockListTestPeer;
};
} // namespace database

#include "blocklist.tpp"