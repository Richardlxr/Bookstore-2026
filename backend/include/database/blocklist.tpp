#pragma once
#include "blocklist.h"
#include "database/filemanager.h"
#include "error/error.h"
#include <cassert>
#include <cstddef>
#include <ios>
#include <memory>
#include <vector>

namespace database {

// ==================== Constructor & Destructor ====================

template <class KEY, class VALUE, std::size_t CAPACITY>
BlockList<KEY, VALUE, CAPACITY>::BlockList(const std::string& metadata_path,
                                           const std::string& data_path)
    : metadata_path_(metadata_path), data_path_(data_path), metadata_manager_(metadata_path),
      data_manager_(data_path), cache_([this](const std::size_t& offset, const Block& block) {
          this->write_back(offset, block);
      }) {
    read_meta_data();
}

template <class KEY, class VALUE, std::size_t CAPACITY>
BlockList<KEY, VALUE, CAPACITY>::~BlockList() {
    flush();
}

// ==================== Metadata ====================

template <class KEY, class VALUE, std::size_t CAPACITY>
void BlockList<KEY, VALUE, CAPACITY>::read_meta_data() {
    assert(metadata_manager_.size() % METADATA_SIZE == 0);
    block_count_ = metadata_manager_.size() / METADATA_SIZE;
    metadata_.reserve(10 * block_count_);
    std::streamoff offset = 0;
    for (std::size_t i = 0; i < block_count_; ++i) {
        metadata_.push_back(metadata_manager_.read<MetaData>(offset));
        offset += METADATA_SIZE;
    }
}

template <class KEY, class VALUE, std::size_t CAPACITY>
void BlockList<KEY, VALUE, CAPACITY>::set_meta_data() {
    std::ofstream file(metadata_path_, std::ios::binary | std::ios::trunc);
    // 重写
    for (const auto& metadata : metadata_) {
        file.write(reinterpret_cast<const char*>(&metadata), sizeof(MetaData));
    }
}

template <class KEY, class VALUE, std::size_t CAPACITY>
void BlockList<KEY, VALUE, CAPACITY>::flush() {
    cache_.flush();
    data_manager_.flush();
    set_meta_data();
    metadata_manager_.flush();
}
// ==================== Cache Helpers ====================

template <class KEY, class VALUE, std::size_t CAPACITY>
void BlockList<KEY, VALUE, CAPACITY>::write_back(std::size_t offset, const Block& block) {
    data_manager_.write(offset, block);
}

template <class KEY, class VALUE, std::size_t CAPACITY>
typename BlockList<KEY, VALUE, CAPACITY>::Block
BlockList<KEY, VALUE, CAPACITY>::read_block(std::size_t offset) {
    const Block* block = cache_.find(offset);

    if (block != nullptr) {
        return *block;
    }

    Block new_block = data_manager_.read<Block>(offset);
    cache_.insert(offset, new_block, false);

    return new_block;
}

template <class KEY, class VALUE, std::size_t CAPACITY>
void BlockList<KEY, VALUE, CAPACITY>::write_block(std::size_t offset, const Block& block) {
    Block* block_found = cache_.find_mutable(offset);

    if (block_found != nullptr) {
        *block_found = block;
        return;
    }

    cache_.insert(offset, block, true);
}

template <class KEY, class VALUE, std::size_t CAPACITY>
void BlockList<KEY, VALUE, CAPACITY>::discard_block(std::size_t offset) {
    cache_.discard(offset);
}

// ==================== Block Management ====================

template <class KEY, class VALUE, std::size_t CAPACITY>
std::size_t BlockList<KEY, VALUE, CAPACITY>::size() {
    std::size_t ret = 0;
    for (std::size_t i = 0; i < block_count_; ++i) {
        const MetaData& it = metadata_[i];
        ret += it.size;
    }
    return ret;
}

template <class KEY, class VALUE, std::size_t CAPACITY>
void BlockList<KEY, VALUE, CAPACITY>::merge(std::size_t left, std::size_t right) {
    assert(right < metadata_.size());
    assert(right == left + 1);
    assert(metadata_[left].size + metadata_[right].size <= CAPACITY);
    assert(left < right);

    --block_count_;

    MetaData& left_meta = metadata_[left];
    MetaData& right_meta = metadata_[right];

    std::size_t offset_left = left_meta.offset;
    std::size_t offset_right = right_meta.offset;

    Block left_block = read_block(offset_left);
    Block right_block = read_block(offset_right);

    for (std::size_t i = 0; i < right_meta.size; ++i) {
        Data<KEY, VALUE>& add = right_block[i];
        left_block[left_meta.size + i] = add;
    }

    write_block(offset_left, left_block);
    discard_block(offset_right);

    left_meta.size += right_meta.size;
    left_meta.max_data = right_meta.max_data;

    metadata_.erase(metadata_.begin() + right);
    dirty_metadata_ = true;
}

template <class KEY, class VALUE, std::size_t CAPACITY>
void BlockList<KEY, VALUE, CAPACITY>::split(std::size_t target) {
    assert(target < metadata_.size());

    // 拷贝原元数据，避免 vector 扩容导致引用失效
    const MetaData old_metadata = metadata_[target];

    assert(old_metadata.size >= 2);
    assert(old_metadata.size <= CAPACITY);

    // 一次性读取整个原始块
    Block old_data = read_block(old_metadata.offset);

    std::size_t left_size = old_metadata.size / 2;
    std::size_t right_size = old_metadata.size - left_size;

    // 构造右块
    Block right_data{};

    for (std::size_t i = 0; i < right_size; ++i) {
        right_data[i] = old_data[left_size + i];
    }

    // 构造左块元数据
    MetaData left_metadata = old_metadata;
    left_metadata.size = left_size;
    left_metadata.max_data = old_data[left_size - 1];

    // 构造右块元数据
    MetaData right_metadata{};
    right_metadata.size = right_size;
    right_metadata.max_data = right_data[right_size - 1];
    right_metadata.offset = data_manager_.append(right_data);

    // 插入右块元数据
    metadata_.insert(metadata_.begin() + target + 1, right_metadata);

    // 更新左块元数据
    metadata_[target] = left_metadata;

    cache_.insert(right_metadata.offset, right_data, false);

    ++block_count_;
    dirty_metadata_ = true;
}

// ==================== CRUD ====================

template <class KEY, class VALUE, std::size_t CAPACITY>
void BlockList<KEY, VALUE, CAPACITY>::insert(const Data<KEY, VALUE>& val) {
    if (block_count_ == 0) {
        MetaData first_metadata{};
        first_metadata.max_data = val;
        first_metadata.size = 1;

        Block data{};
        data[0] = val;
        first_metadata.offset = data_manager_.append(data);
        cache_.insert(first_metadata.offset, data, false);
        metadata_.push_back(first_metadata);
        dirty_metadata_ = true;
        ++block_count_;
        return;
    }

    std::size_t target = find_target_metadata(val);

    MetaData& target_metadata = metadata_[target];

    try {
        Block data = read_block(target_metadata.offset);
        std::size_t size = target_metadata.size;

        std::size_t right = find_insert_pos_in_block(data, size, val);

        assert(target_metadata.size + 1 <= CAPACITY);

        dirty_metadata_ = true;
        for (size_t i = target_metadata.size - 1; i >= right; --i) {
            data[i + 1] = data[i];
            if (i == 0) {
                break;
            }
            // 防止下溢
        }

        data[right] = val;

        // data_manager_.write(target_metadata.offset, data);
        write_block(target_metadata.offset, data);

        ++target_metadata.size;
        if (target_metadata.max_data < val) {
            target_metadata.max_data = val;
        }
        if (target_metadata.size == CAPACITY) {
            split(target);
        }
    } catch (const bookstore::BookStoreError& e) {
        return;
    }
}

template <class KEY, class VALUE, std::size_t CAPACITY>
void BlockList<KEY, VALUE, CAPACITY>::erase(const Data<KEY, VALUE>& val) {
    bool exist = false;
    std::size_t target_index = -1;

    if (block_count_ == 0) {
        return;
    }
    std::size_t target = find_target_metadata(val);
    MetaData& target_metadata = metadata_[target];

    // Block data = data_manager_.read<Block>(target_metadata.offset);
    Block data = read_block(target_metadata.offset);
    std::size_t size = target_metadata.size;

    std::size_t left = 0;
    std::size_t right = size;
    std::size_t mid = left + (right - left) / 2;

    while (left < right) {
        mid = left + (right - left) / 2;
        const Data<KEY, VALUE>& mid_data = data[mid];
        if (mid_data < val) {
            left = mid + 1;
        } else if (mid_data == val) {
            exist = true;
            target_index = mid;
            break;
        } else {
            right = mid;
        }
    }

    if (!exist) {
        return;
    }
    dirty_metadata_ = true;
    if (target_metadata.size == 1) {
        discard_block(target_metadata.offset);
        metadata_.erase(metadata_.begin() + target);
        --block_count_;
    } else {
        for (std::size_t i = target_index + 1; i < target_metadata.size; ++i) {
            data[i - 1] = data[i];
        }
        // data_manager_.write(target_metadata.offset, data);
        write_block(target_metadata.offset, data);

        if (target_index == target_metadata.size - 1) {
            target_metadata.max_data = data[target_index - 1];
        }

        --target_metadata.size;

        if (target_metadata.size <= MERGE_THRESHOLD) {
            if (target >= 1 && metadata_[target - 1].size + target_metadata.size <= MERGE_LIMIT) {
                merge(target - 1, target);
                return;
            }
            if (target < block_count_ - 1 &&
                metadata_[target + 1].size + target_metadata.size <= MERGE_LIMIT) {
                merge(target, target + 1);
                return;
            }
        }
    }
}

template <class KEY, class VALUE, std::size_t CAPACITY>
bool BlockList<KEY, VALUE, CAPACITY>::exist(const Data<KEY, VALUE>& val) {
    if (block_count_ == 0) {
        return false;
    }
    std::size_t target = find_target_metadata(val);

    MetaData& target_metadata = metadata_[target];

    // Block data = data_manager_.read<Block>(target_metadata.offset);
    Block data = read_block(target_metadata.offset);
    std::size_t size = target_metadata.size;

    std::size_t left = 0;
    std::size_t right = size;

    while (left < right) {
        std::size_t mid = left + (right - left) / 2;
        const Data<KEY, VALUE>& mid_data = data[mid];

        if (mid_data < val) {
            left = mid + 1;
        } else if (mid_data == val) {
            return true;
        } else {
            right = mid;
        }
    }

    return false;
}

template <class KEY, class VALUE, std::size_t CAPACITY>
std::vector<VALUE> BlockList<KEY, VALUE, CAPACITY>::find(const KEY& key) {
    std::vector<VALUE> ret{};

    if (block_count_ == 0) {
        return ret;
    }

    // 二分查找第一个 max_data.key >= key 的块
    std::size_t left = 0;
    std::size_t right = block_count_;

    while (left < right) {
        std::size_t mid = left + (right - left) / 2;
        const MetaData& it = metadata_[mid];

        if (Data<KEY, VALUE>::compare_key(it.max_data.key, key) < 0) {
            left = mid + 1;
        } else {
            right = mid;
        }
    }

    std::size_t target = left;

    // 所有块的 max_data.key 都小于 key
    if (target == block_count_) {
        return ret;
    }

    // 从第一个可能包含 key 的块开始向后遍历
    for (std::size_t i = target; i < block_count_; ++i) {
        const MetaData& target_metadata = metadata_[i];
        // Block data = data_manager_.read<Block>(target_metadata.offset);
        Block data = read_block(target_metadata.offset);

        for (std::size_t j = 0; j < target_metadata.size; ++j) {
            int cmp = Data<KEY, VALUE>::compare_key(data[j].key, key);

            if (cmp < 0) {
                continue;
            }

            if (cmp == 0) {
                ret.push_back(data[j].value);
            } else {
                return ret;
            }
        }
    }

    return ret;
}

template <class KEY, class VALUE, std::size_t CAPACITY>
void BlockList<KEY, VALUE, CAPACITY>::modify(const Data<KEY, VALUE>& old_val,
                                             const Data<KEY, VALUE>& new_val) {

    if (exist(old_val)) {
        erase(old_val);
        insert(new_val);
    }
}

// ==================== Iterator ====================

template <class KEY, class VALUE, std::size_t CAPACITY>
BlockList<KEY, VALUE, CAPACITY>::Iterator::Iterator(BlockList* owner,
                                                    std::size_t block_index,
                                                    std::size_t data_index)
    : owner_(owner), block_index_(block_index), data_index_(data_index) {
    if (owner_ != nullptr && block_index_ < owner_->block_count_) {
        load_block(block_index_);
    }
}

template <class KEY, class VALUE, std::size_t CAPACITY>
void BlockList<KEY, VALUE, CAPACITY>::Iterator::load_block(std::size_t block_index) {
    const MetaData& target = owner_->metadata_[block_index];

    buffer_ = owner_->read_block(target.offset);
}

template <class KEY, class VALUE, std::size_t CAPACITY>
void BlockList<KEY, VALUE, CAPACITY>::Iterator::check_valid() const {
    if (owner_ == nullptr || block_index_ >= owner_->block_count_ ||
        data_index_ >= owner_->metadata_[block_index_].size) {
        throw bookstore::BookStoreError("Invalid Iterator");
    }
}

template <class KEY, class VALUE, std::size_t CAPACITY>
typename BlockList<KEY, VALUE, CAPACITY>::Iterator::reference
BlockList<KEY, VALUE, CAPACITY>::Iterator::operator*() const {
    check_valid();

    return buffer_[data_index_];
}

template <class KEY, class VALUE, std::size_t CAPACITY>
typename BlockList<KEY, VALUE, CAPACITY>::Iterator::pointer
BlockList<KEY, VALUE, CAPACITY>::Iterator::operator->() const {
    return std::addressof(operator*());
}

template <class KEY, class VALUE, std::size_t CAPACITY>
typename BlockList<KEY, VALUE, CAPACITY>::Iterator&
BlockList<KEY, VALUE, CAPACITY>::Iterator::operator++() {
    check_valid();

    const MetaData& meta = owner_->metadata_[block_index_];

    if (data_index_ + 1 < meta.size) {
        ++data_index_;
    } else {
        const std::size_t next_block_index = block_index_ + 1;

        if (next_block_index < owner_->block_count_) {
            load_block(next_block_index);
        }

        block_index_ = next_block_index;
        data_index_ = 0;
    }

    return *this;
}

template <class KEY, class VALUE, std::size_t CAPACITY>
typename BlockList<KEY, VALUE, CAPACITY>::Iterator
BlockList<KEY, VALUE, CAPACITY>::Iterator::operator++(int) {
    Iterator ret = *this;

    ++(*this);

    return ret;
}

template <class KEY, class VALUE, std::size_t CAPACITY>
typename BlockList<KEY, VALUE, CAPACITY>::Iterator&
BlockList<KEY, VALUE, CAPACITY>::Iterator::operator--() {
    if (owner_ == nullptr || (block_index_ == 0 && data_index_ == 0)) {
        throw bookstore::BookStoreError("Invalid Iterator");
    }

    if (data_index_ > 0) {
        --data_index_;
    } else {
        const std::size_t next_block_index = block_index_ - 1;

        if (next_block_index >= 0) {
            load_block(next_block_index);
        }

        block_index_ = next_block_index;
        const MetaData& next_meta = owner_->metadata_[next_block_index];
        data_index_ = next_meta.size - 1;
    }

    return *this;
}

template <class KEY, class VALUE, std::size_t CAPACITY>
typename BlockList<KEY, VALUE, CAPACITY>::Iterator
BlockList<KEY, VALUE, CAPACITY>::Iterator::operator--(int) {
    Iterator ret = *this;

    --(*this);

    return ret;
}

template <class KEY, class VALUE, std::size_t CAPACITY>
bool BlockList<KEY, VALUE, CAPACITY>::Iterator::operator==(const Iterator& other) const noexcept {
    return owner_ == other.owner_ && block_index_ == other.block_index_ &&
           data_index_ == other.data_index_;
}

template <class KEY, class VALUE, std::size_t CAPACITY>
bool BlockList<KEY, VALUE, CAPACITY>::Iterator::operator!=(const Iterator& other) const noexcept {
    return !(*this == other);
}

// ==================== Iteration Interface ====================

template <class KEY, class VALUE, std::size_t CAPACITY>
typename BlockList<KEY, VALUE, CAPACITY>::Iterator BlockList<KEY, VALUE, CAPACITY>::begin() {
    return Iterator(this, 0, 0);
}

template <class KEY, class VALUE, std::size_t CAPACITY>
typename BlockList<KEY, VALUE, CAPACITY>::Iterator BlockList<KEY, VALUE, CAPACITY>::end() {
    return Iterator(this, block_count_, 0);
}

} // namespace database
