#pragma once
#include "database/lru_cache.h"
#include "error/error.h"
#include "filemanager.h"
#include <array>
#include <cassert>
#include <cstddef>
#include <cstring>
#include <ios>
#include <iterator>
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

    static constexpr bool IS_CHAR_ARRAY =
        std::is_array_v<KEY> && std::is_same_v<std::remove_extent_t<KEY>, char>;

    using KeyParam = std::conditional_t<IS_CHAR_ARRAY, const char*, const KEY&>;

public:
    /**
     * @brief Compare two keys using three-way ordering
     *
     * @param a First key
     * @param b Second key
     * @return Negative if a < b, 0 if a == b, positive if a > b
     */
    static int compare_key(const KEY& a, const KEY& b) { return compare(a, b); }

    /**
     * @brief Compare two values using three-way ordering
     *
     * @param a First value
     * @param b Second value
     * @return Negative if a < b, 0 if a == b, positive if a > b
     */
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

    /**
     * @brief Default-construct a zero-initialized entry
     */
    Data() : key{}, value{} {}

    /**
     * @brief Construct an entry from a key and value
     *
     * @param k Key value (or null-terminated C-string when KEY is a char array)
     * @param v Associated value
     * @throws std::length_error if KEY is a char array and std::strlen(k) >= extent
     */
    Data(KeyParam k, const VALUE& v) : key{}, value(v) {
        if constexpr (IS_CHAR_ARRAY) {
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
 * @tparam CAPACITY Maximum number of entries per block (must be >= 4)
 */
template <class KEY, class VALUE, std::size_t CAPACITY = 128> class BlockList {
    static_assert(CAPACITY >= 4, "CAPACITY is too small");
    static_assert(std::is_trivially_copyable_v<Data<KEY, VALUE>>);

private:
    static constexpr std::size_t MERGE_THRESHOLD = CAPACITY / 4;
    static constexpr std::size_t MERGE_LIMIT = CAPACITY * 3 / 4;

    /**
     * @brief In-memory directory entry describing a single block on disk
     */
    struct MetaData {
        std::streamoff offset{0};
        std::size_t size{0};
        Data<KEY, VALUE> max_data{};
    };

    using Block = std::array<Data<KEY, VALUE>, CAPACITY>;

    static constexpr std::size_t METADATA_SIZE = sizeof(MetaData);
    static constexpr std::size_t BLOCK_SIZE = sizeof(Block);
    static constexpr std::size_t DATA_SIZE = sizeof(Data<KEY, VALUE>);

    std::vector<MetaData> metadata_{};
    std::size_t block_count_{0};

    std::string metadata_path_;
    std::string data_path_;

    FileManager metadata_manager_;
    FileManager data_manager_;

    bool dirty_metadata_ = false;

    LRUCache<std::size_t, Block> cache_;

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
        assert(size > 0 && size <= CAPACITY);

        std::size_t left = 0;
        std::size_t right = size - 1;

        while (left < right) {
            std::size_t mid = left + (right - left) / 2;
            const Data<KEY, VALUE>& mid_data = data[mid];

            if (mid_data < val) {
                left = mid + 1;
            } else if (mid_data == val) {
                throw bookstore::BookStoreError("Same data already exists.");
            } else {
                right = mid;
            }
        }

        if (data[left] == val) {
            throw bookstore::BookStoreError("Same data already exists.");
        }

        return data[left] < val ? left + 1 : left;
    }

    /**
     * @brief Persist a dirty cached block back to the data file at the given offset
     *
     * @param offset Byte offset of the block in the data file
     * @param block Block data to write back
     */
    void write_back(std::size_t offset, const Block& block);

    /**
     * @brief Read a block by offset via the cache, loading from disk on cache miss
     *
     * @param offset Byte offset of the block in the data file
     * @return Copy of the requested block
     */
    Block read_block(std::size_t offset);

    /**
     * @brief Write a block into the cache at the given offset
     *
     * @param offset Byte offset of the block in the data file
     * @param block Block data to store
     */
    void write_block(std::size_t offset, const Block& block);

    /**
     * @brief Discard a cached block entry without writing it back to disk
     *
     * @param offset Byte offset of the block in the data file
     */
    void discard_block(std::size_t offset);

public:
    /**
     * @brief Iterator traversing all entries in logical (key, value) order (forward and backward)
     */
    class Iterator {
        friend class BlockList;

    public:
        using iterator_category = std::input_iterator_tag;
        using value_type = Data<KEY, VALUE>;
        using difference_type = std::ptrdiff_t;
        using pointer = const value_type*;
        using reference = const value_type&;

    private:
        BlockList* owner_ = nullptr;
        std::size_t block_index_ = 0;
        std::size_t data_index_ = 0;

        Block buffer_{};

        /**
         * @brief Construct an iterator positioned at a specific block and intra-block index
         *
         * @param owner Owning BlockList instance
         * @param block_index Logical index of the block in metadata_
         * @param data_index Entry index within the block
         */
        Iterator(BlockList* owner, std::size_t block_index, std::size_t data_index);

        /**
         * @brief Read the block at the given logical index from disk into buffer_
         *
         * @param block_index Logical index of the block in metadata_
         */
        void load_block(std::size_t block_index);

        /**
         * @brief Verify that the iterator points to a valid entry
         *
         * @throws bookstore::BookStoreError if the iterator is null, past-the-end, or out of range
         */
        void check_valid() const;

    public:
        /**
         * @brief Default-construct a null iterator
         */
        Iterator() = default;

        /**
         * @brief Dereference the iterator to access the current entry
         *
         * @return Const reference to the current Data entry
         * @throws bookstore::BookStoreError if the iterator is invalid
         */
        reference operator*() const;

        /**
         * @brief Access members of the current entry
         *
         * @return Const pointer to the current Data entry
         * @throws bookstore::BookStoreError if the iterator is invalid
         */
        pointer operator->() const;

        /**
         * @brief Advance the iterator to the next entry in logical order (prefix)
         *
         * @return Reference to this iterator after advancing
         * @throws bookstore::BookStoreError if the iterator is invalid
         */
        Iterator& operator++();

        /**
         * @brief Advance the iterator to the next entry in logical order (postfix)
         *
         * @return Copy of the iterator prior to advancing
         * @throws bookstore::BookStoreError if the iterator is invalid
         */
        Iterator operator++(int);

        /**
         * @brief Move the iterator to the previous entry in logical order (prefix)
         *
         * @return Reference to this iterator after moving backward
         * @throws bookstore::BookStoreError if the iterator is invalid or cannot be decremented
         */
        Iterator& operator--();

        /**
         * @brief Move the iterator to the previous entry in logical order (postfix)
         *
         * @return Copy of the iterator prior to moving backward
         * @throws bookstore::BookStoreError if the iterator is invalid or cannot be decremented
         */
        Iterator operator--(int);

        /**
         * @brief Compare two iterators for equality
         *
         * @param other Iterator to compare against
         * @return true if both iterators refer to the same owner and position
         */
        bool operator==(const Iterator& other) const noexcept;

        /**
         * @brief Compare two iterators for inequality
         *
         * @param other Iterator to compare against
         * @return true if the iterators differ in owner or position
         */
        bool operator!=(const Iterator& other) const noexcept;
    };

    /**
     * @brief Return an iterator to the first entry in ascending order
     *
     * @return Iterator pointing to the beginning (equals end() if empty)
     */
    Iterator begin();

    /**
     * @brief Return a past-the-end iterator for this block list
     *
     * @return Past-the-end iterator
     */
    Iterator end();

    /**
     * @brief Construct a BlockList backed by metadata and data files
     *
     * @param metadata_path Path to the metadata file
     * @param data_path Path to the block data file
     */
    BlockList(const std::string& metadata_path, const std::string& data_path);

    BlockList(const BlockList& other) = delete;
    BlockList& operator=(const BlockList& other) = delete;
    BlockList(const BlockList&& other) = delete;
    BlockList& operator=(const BlockList&& other) = delete;

    /**
     * @brief Flush pending in-memory metadata and dirty cached blocks to disk
     */
    void flush();

    /**
     * @brief Return the total number of entries stored in the block list
     *
     * @return Total number of entries across all blocks
     */
    std::size_t size();

    /**
     * @brief Merge two adjacent blocks
     *
     * @param left Index of the left block in metadata_
     * @param right Index of the right block in metadata_
     */
    void merge(std::size_t left, std::size_t right);

    /**
     * @brief Split an oversized block into two blocks
     *
     * @param target Index of the target block in metadata_
     */
    void split(std::size_t target);

    /**
     * @brief Insert a key-value entry into the block list
     *
     * @param val Entry to insert
     */
    void insert(const Data<KEY, VALUE>& val);

    /**
     * @brief Remove a key-value entry from the block list
     *
     * @param val Entry to remove
     */
    void erase(const Data<KEY, VALUE>& val);

    /**
     * @brief Check whether a key-value entry exists in the block list
     *
     * @param val Entry to look up
     * @return true if the entry exists, false otherwise
     */
    bool exist(const Data<KEY, VALUE>& val);

    /**
     * @brief Find all values associated with the given key
     *
     * @param key Key to query
     * @return All matching values ordered by value
     */
    std::vector<VALUE> find(const KEY& key);

    /**
     * @brief Replace an existing entry with a new entry, or insert if absent
     *
     * @param old_val Existing entry to replace
     * @param new_val New entry to store
     */
    void modify(const Data<KEY, VALUE>& old_val, const Data<KEY, VALUE>& new_val);

    /**
     * @brief Destroy the BlockList and flush pending metadata and dirty cached blocks to disk
     */
    ~BlockList();

    friend class BlockListTestPeer;
};
} // namespace database

#include "blocklist.tpp"
