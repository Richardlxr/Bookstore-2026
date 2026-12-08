#pragma once
#include "filemanager.h"
#include <array>
#include <cstddef>
#include <ios>
#include <optional>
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

    friend inline bool operator<(const Data& data1, const Data& data2) {
        if (data1.key != data2.key) {
            return data1.key < data2.key;
        }
        return data1.value < data2.value;
    }
    friend inline bool operator==(const Data& data1, const Data& data2) {
        return data1.key == data2.key && data1.value == data2.value;
    }
    friend inline bool operator>(const Data& data1, const Data& data2) {
        return !(data1 < data2) && !(data1 == data2);
    }

    Data() : key{}, value{} {}
};

/**
 * @brief Disk-backed unrolled linked list supporting multi-value keys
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

    std::size_t metadata_size_ = sizeof(MetaData);
    std::vector<MetaData> metadata_;
    std::size_t block_count_;

    using Block = std::array<Data<KEY, VALUE>, Capacity>;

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

public:
    /**
     * @brief Construct a BlockList backed by metadata and data files
     *
     * @param metadata_path Path to the metadata file
     * @param data_path Path to the block data file
     */
    BlockList(std::string metadata_path, std::string data_path);

    BlockList(const Block& other) = delete;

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