#pragma once
#include "blocklist.h"
#include <cstddef>
#include <string>
#include <vector>

namespace database {
template <class KEY, class VALUE, std::size_t CAPACITY = 128> class DataBase {
private:
    std::string logic_data_path_;
    std::string metadata_path_;
    std::string data_path_;

    BlockList<KEY, VALUE, CAPACITY> blocklist_;

    static constexpr bool is_char_array =
        std::is_array_v<KEY> && std::is_same_v<std::remove_extent_t<KEY>, char>;
    using FindKey = std::conditional_t<is_char_array, const char*, const KEY&>;

public:
    explicit DataBase(const std::string& logic_database_path);

    void insert(const Data<KEY, VALUE>& val);

    void erase(const Data<KEY, VALUE>& val);

    std::vector<VALUE> find(FindKey key);

    void modify(const Data<KEY, VALUE>& old_val, const Data<KEY, VALUE>& new_val);
};
} // namespace database

#include "database.tpp"