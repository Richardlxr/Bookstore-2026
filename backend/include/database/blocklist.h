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
};

template <class KEY, class VALUE, std::size_t Capacity = 128> class BlockList {
    static_assert(Capacity >= 4, "Capacity is too small");
    static_assert(std::is_trivially_copyable_v<Data<KEY, VALUE>>);

private:
    static constexpr std::size_t MERGE_THRESHOLD = Capacity / 4;
    static constexpr std::size_t MERGE_LIMIT = Capacity * 3 / 4;

    struct MetaData {
        std::streamoff offset;
        std::size_t size;
        Data<KEY, VALUE> max_data;
    };

    std::vector<MetaData> metadata_;
    std::size_t block_count_;

    using Block = std::array<Data<KEY, VALUE>, Capacity>;

    std::string metadata_path_;
    std::string data_path_;

    FileManager metadata_manager_;
    FileManager data_manager_;

    bool dirty_metadata_ = false;

    void read_meta_data();

    void set_meta_data();

public:
    BlockList(std::string metadata_path, std::string data_path);

    BlockList(const Block& other) = delete;

    void flush();

    void Merge(std::size_t left, std::size_t right);

    void Split(std::size_t target);

    void Insert(const Data<KEY, VALUE>& val);

    void Erase(const Data<KEY, VALUE>& val);

    bool Exist(const Data<KEY, VALUE>& val);

    std::vector<VALUE> Find(const KEY& key);
    /**
     * @brief Insert if exists,else modify
     *
     * @param old_val Value to find
     * @param new_val Value to insert or modify
     */
    void Modify(const Data<KEY, VALUE>& old_val, const Data<KEY, VALUE>& new_val);

    ~BlockList();
};
} // namespace database