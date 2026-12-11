#pragma once
#include "database.h"
#include "database/blocklist.h"
#include <cstddef>
#include <cstring>
#include <filesystem>
#include <type_traits>

namespace database {
template <class KEY, class VALUE, std::size_t CAPACITY>
DataBase<KEY, VALUE, CAPACITY>::DataBase(const std::string& logic_data_path)
    : logic_data_path_(logic_data_path), metadata_path_(logic_data_path_ + ".metadata"),
      data_path_(logic_data_path_ + ".data"), blocklist_(metadata_path_, data_path_) {}

template <class KEY, class VALUE, std::size_t CAPACITY>
std::size_t DataBase<KEY, VALUE, CAPACITY>::size() {
    return blocklist_.size();
}

template <class KEY, class VALUE, std::size_t CAPACITY>
void DataBase<KEY, VALUE, CAPACITY>::insert(const Data<KEY, VALUE>& val) {
    blocklist_.insert(val);
}

template <class KEY, class VALUE, std::size_t CAPACITY>
void DataBase<KEY, VALUE, CAPACITY>::erase(const Data<KEY, VALUE>& val) {
    blocklist_.erase(val);
}

template <class KEY, class VALUE, std::size_t CAPACITY>
std::vector<VALUE> DataBase<KEY, VALUE, CAPACITY>::find(FindKey key) {
    if constexpr (std::is_array_v<KEY> && std::is_same_v<std::remove_extent_t<KEY>, char>) {
        if (key == nullptr) {
            throw std::invalid_argument("Null key");
        }

        if (std::strlen(key) >= std::extent_v<KEY>) {
            throw std::length_error("Key is too long");
        }

        KEY param{};
        std::strcpy(param, key);

        return blocklist_.find(param);
    } else {
        return blocklist_.find(key);
    }
}

template <class KEY, class VALUE, std::size_t CAPACITY>
void DataBase<KEY, VALUE, CAPACITY>::modify(const Data<KEY, VALUE>& old_val,
                                            const Data<KEY, VALUE>& new_val) {
    blocklist_.modify(old_val, new_val);
}

template <class KEY, class VALUE, std::size_t CAPACITY>
typename DataBase<KEY, VALUE, CAPACITY>::Iterator DataBase<KEY, VALUE, CAPACITY>::begin() {
    return blocklist_.begin();
}

template <class KEY, class VALUE, std::size_t CAPACITY>
typename DataBase<KEY, VALUE, CAPACITY>::Iterator DataBase<KEY, VALUE, CAPACITY>::end() {
    return blocklist_.end();
}

} // namespace database