#pragma once
#include "blocklist.h"
#include "error/error.h"
#include <cassert>
#include <cstddef>
#include <ios>

namespace database {

// ==================== Constructor & Destructor ====================

template <class KEY, class VALUE, std::size_t Capacity>
BlockList<KEY, VALUE, Capacity>::BlockList(std::string metadata_path, std::string data_path)
    : metadata_path_(metadata_path), data_path_(data_path), metadata_manager_(metadata_path),
      data_manager_(data_path) {
    read_meta_data();
}

template <class KEY, class VALUE, std::size_t Capacity>
BlockList<KEY, VALUE, Capacity>::~BlockList() {}

// ==================== Metadata ====================

template <class KEY, class VALUE, std::size_t Capacity>
void BlockList<KEY, VALUE, Capacity>::read_meta_data() {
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
    std::streamoff offset = 0;
    for (std::size_t i = 0; i < block_count_; ++i) {
        metadata_manager_.write(offset, metadata_[i]);
        offset += metadata_size_;
    }
}

template <class KEY, class VALUE, std::size_t Capacity>
void BlockList<KEY, VALUE, Capacity>::flush() {
    set_meta_data();
}

// ==================== Block Management ====================

template <class KEY, class VALUE, std::size_t Capacity>
void BlockList<KEY, VALUE, Capacity>::Merge(std::size_t left, std::size_t right) {
    assert(left < right);

    --block_count_;

    MetaData left_ = metadata_[left];
    MetaData right_ = metadata_[right];

    std::streamoff offset_left = left_.offset + data_size * left_.size;
    std::streamoff offset_right = right_.offset;
    for (int i = 0; i < right_.size; ++i) {
        Data<KEY, VALUE> add = data_manager_.read<Data<KEY, VALUE>>(offset_right);
        data_manager_.write(offset_left, add);
        offset_left += data_size;
        offset_right += data_size;
    }

    left_.size += right_.size;
    left_.max_data = right_.max_data;

    metadata_.erase(right);

    dirty_metadata_ = true;
}

template <class KEY, class VALUE, std::size_t Capacity>
void BlockList<KEY, VALUE, Capacity>::Split(std::size_t target) {

    MetaData& metadata_need_split = metadata_[target];

    MetaData& last_metadata = metadata_[block_count_ - 1];

    ++block_count_;

    MetaData new_metadata_right;
    new_metadata_right.max_data = metadata_need_split.max_data;
    new_metadata_right.size = metadata_need_split.size - (metadata_need_split.size / 2);

    std::size_t copy_begin = metadata_need_split.size / 2;
    std::size_t copy_end = metadata_need_split.size - 1;

    Block added_data;

    std::streamoff offset_of_data = metadata_need_split.offset + (copy_begin)*data_size;

    for (std::size_t i = 0; i < copy_end - copy_begin + 1; ++i) {
        added_data[i] = data_manager_.read<Data<KEY, VALUE>>(offset_of_data);
        offset_of_data += data_size;
    }
    new_metadata_right.offset = data_manager_.append(added_data); // 在最后追加
    metadata_.insert(target + 1, new_metadata_right);

    metadata_need_split.size /= 2;
    metadata_need_split.max_data = data_manager_.read<Data<KEY, VALUE>>(
        metadata_need_split.offset + data_size * (metadata_need_split.size - 1));

    dirty_metadata_ = true;
}

// ==================== CRUD ====================

template <class KEY, class VALUE, std::size_t Capacity>
void BlockList<KEY, VALUE, Capacity>::Insert(const Data<KEY, VALUE>& val) {
    std::size_t target = find_target_metadata(val);

    MetaData& target_metadata = metadata_[target];

    try {
        Block data = data_manager_.read<Block>(target_metadata.offset);
        std::size_t size = target_metadata.size - 1;

        std::size_t right_ = find_insert_pos_in_block(data, size, val);

        assert(target_metadata.size + 1 <= Capacity);

        for (size_t i = target_metadata.size - 1; i >= right_; --i) {
            data[i + 1] = data[i];
            if (i == 0) {
                break;
            }
            // 防止下溢
        }

        data[right_] = val;

        data_manager_.write(target_metadata.offset, data);

        ++target_metadata.size;
        if (target_metadata.max_data < val) {
            target_metadata.max_data = val;
        }

        if (target_metadata.size == Capacity) {
            Split(target);
        }
    } catch (bookstore::BookStoreError) {
        return;
    }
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
