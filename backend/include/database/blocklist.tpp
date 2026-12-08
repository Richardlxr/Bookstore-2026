#pragma once
#include "blocklist.h"
#include <cassert>
#include <ios>

namespace database {

// ==================== Constructor & Destructor ====================

template <class KEY, class VALUE, std::size_t Capacity>
BlockList<KEY, VALUE, Capacity>::BlockList(std::string metadata_path, std::string data_path)
    : metadata_path_(metadata_path), data_path_(data_path), metadata_manager_(metadata_path),
      data_manager_(data_path) {
    // TODO: 初始化列表及构造逻辑
    read_meta_data();
}

template <class KEY, class VALUE, std::size_t Capacity>
BlockList<KEY, VALUE, Capacity>::~BlockList() {
    // TODO
}

// ==================== Metadata ====================

template <class KEY, class VALUE, std::size_t Capacity>
void BlockList<KEY, VALUE, Capacity>::read_meta_data() {
    // TODO
    assert(metadata_manager_.size() % metadata_size_ == 0);
    block_count_ = metadata_manager_.size() / metadata_size_;
    metadata_.reserve(10 * block_count_);
    std::streamoff offset = 0;
    for (std::size_t i = 0; i < block_count_; ++i) {
        metadata_.push_back(metadata_manager_.read<MetaData>(offset));
        offset += metadata_size_;
    }
}

template <class KEY, class VALUE, std::size_t Capacity>
void BlockList<KEY, VALUE, Capacity>::set_meta_data() {
    // TODO
}

template <class KEY, class VALUE, std::size_t Capacity>
void BlockList<KEY, VALUE, Capacity>::flush() {
    // TODO
}

// ==================== Block Management ====================

template <class KEY, class VALUE, std::size_t Capacity>
void BlockList<KEY, VALUE, Capacity>::Merge(std::size_t left, std::size_t right) {
    // TODO
}

template <class KEY, class VALUE, std::size_t Capacity>
void BlockList<KEY, VALUE, Capacity>::Split(std::size_t target) {
    // TODO
}

// ==================== CRUD ====================

template <class KEY, class VALUE, std::size_t Capacity>
void BlockList<KEY, VALUE, Capacity>::Insert(const Data<KEY, VALUE>& val) {
    // TODO
}

template <class KEY, class VALUE, std::size_t Capacity>
void BlockList<KEY, VALUE, Capacity>::Erase(const Data<KEY, VALUE>& val) {
    // TODO
}

template <class KEY, class VALUE, std::size_t Capacity>
bool BlockList<KEY, VALUE, Capacity>::Exist(const Data<KEY, VALUE>& val) {
    // TODO: return
}

template <class KEY, class VALUE, std::size_t Capacity>
std::vector<VALUE> BlockList<KEY, VALUE, Capacity>::Find(const KEY& key) {
    // TODO: return
}

template <class KEY, class VALUE, std::size_t Capacity>
void BlockList<KEY, VALUE, Capacity>::Modify(const Data<KEY, VALUE>& old_val,
                                             const Data<KEY, VALUE>& new_val) {
    // TODO
}

} // namespace database
