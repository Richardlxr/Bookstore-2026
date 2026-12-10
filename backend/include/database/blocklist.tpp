#pragma once
#include "blocklist.h"
#include "database/filemanager.h"
#include "error/error.h"
#include <cassert>
#include <cstddef>
#include <ios>
#include <vector>

namespace database {

// ==================== Constructor & Destructor ====================

template <class KEY, class VALUE, std::size_t Capacity>
BlockList<KEY, VALUE, Capacity>::BlockList(const std::string& metadata_path,
                                           const std::string& data_path)
    : metadata_path_(metadata_path), data_path_(data_path), metadata_manager_(metadata_path),
      data_manager_(data_path) {
    read_meta_data();
}

template <class KEY, class VALUE, std::size_t Capacity>
BlockList<KEY, VALUE, Capacity>::~BlockList() {
    if (dirty_metadata_) {
        flush();
    }
}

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
    std::ofstream file(metadata_path_, std::ios::binary | std::ios::trunc);
    // 重写
    for (const auto& metadata : metadata_) {
        file.write(reinterpret_cast<const char*>(&metadata), sizeof(MetaData));
    }
}

template <class KEY, class VALUE, std::size_t Capacity>
void BlockList<KEY, VALUE, Capacity>::flush() {
    set_meta_data();
    data_manager_.flush();
    metadata_manager_.flush();
}

// ==================== Block Management ====================

template <class KEY, class VALUE, std::size_t Capacity>
void BlockList<KEY, VALUE, Capacity>::Merge(std::size_t left, std::size_t right) {
    assert(right < metadata_.size());
    assert(right == left + 1);
    assert(metadata_[left].size + metadata_[right].size <= Capacity);
    assert(left < right);

    --block_count_;

    MetaData& left_ = metadata_[left];
    MetaData& right_ = metadata_[right];

    std::streamoff offset_left = left_.offset + data_size * left_.size;
    std::streamoff offset_right = right_.offset;
    for (std::size_t i = 0; i < right_.size; ++i) {
        Data<KEY, VALUE> add = data_manager_.read<Data<KEY, VALUE>>(offset_right);
        data_manager_.write(offset_left, add);
        offset_left += data_size;
        offset_right += data_size;
    }

    left_.size += right_.size;
    left_.max_data = right_.max_data;

    metadata_.erase(metadata_.begin() + right);
    dirty_metadata_ = true;
}

template <class KEY, class VALUE, std::size_t Capacity>
void BlockList<KEY, VALUE, Capacity>::Split(std::size_t target) {
    assert(target < metadata_.size());

    // 拷贝原元数据，避免 vector 扩容导致引用失效
    const MetaData old_metadata = metadata_[target];

    assert(old_metadata.size >= 2);
    assert(old_metadata.size <= Capacity);

    // 一次性读取整个原始块
    Block old_data = data_manager_.read<Block>(old_metadata.offset);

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

    ++block_count_;
    dirty_metadata_ = true;
}

// ==================== CRUD ====================

template <class KEY, class VALUE, std::size_t Capacity>
void BlockList<KEY, VALUE, Capacity>::Insert(const Data<KEY, VALUE>& val) {
    if (block_count_ == 0) {
        MetaData first_metadata;
        first_metadata.max_data = val;
        first_metadata.size = 1;

        Block data;
        data[0] = val;
        first_metadata.offset = data_manager_.append(data);
        metadata_.push_back(first_metadata);
        dirty_metadata_ = true;
        ++block_count_;
        return;
    }

    std::size_t target = find_target_metadata(val);

    MetaData& target_metadata = metadata_[target];

    try {
        Block data = data_manager_.read<Block>(target_metadata.offset);
        std::size_t size = target_metadata.size;

        std::size_t right_ = find_insert_pos_in_block(data, size, val);

        assert(target_metadata.size + 1 <= Capacity);

        dirty_metadata_ = true;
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
    } catch (const bookstore::BookStoreError& e) {
        return;
    }
}

template <class KEY, class VALUE, std::size_t Capacity>
void BlockList<KEY, VALUE, Capacity>::Erase(const Data<KEY, VALUE>& val) {
    bool exist = false;
    std::size_t target_index = -1;

    if (block_count_ == 0) {
        return;
    }
    std::size_t target = find_target_metadata(val);
    MetaData& target_metadata = metadata_[target];

    Block data = data_manager_.read<Block>(target_metadata.offset);
    std::size_t size = target_metadata.size;

    std::size_t left_ = 0;
    std::size_t right_ = size;
    std::size_t mid_ = left_ + (right_ - left_) / 2;

    while (left_ < right_) {
        mid_ = left_ + (right_ - left_) / 2;
        const Data<KEY, VALUE>& mid_data = data[mid_];
        if (mid_data < val) {
            left_ = mid_ + 1;
        } else if (mid_data == val) {
            exist = true;
            target_index = mid_;
            break;
        } else {
            right_ = mid_;
        }
    }

    if (!exist) {
        return;
    }
    dirty_metadata_ = true;
    if (target_metadata.size == 1) {
        metadata_.erase(metadata_.begin() + target);
        --block_count_;
    } else {
        for (std::size_t i = target_index + 1; i < target_metadata.size; ++i) {
            data[i - 1] = data[i];
        }
        data_manager_.write(target_metadata.offset, data);

        if (target_index == target_metadata.size - 1) {
            target_metadata.max_data = data[target_index - 1];
        }

        --target_metadata.size;

        if (target_metadata.size <= MERGE_THRESHOLD) {
            if (target >= 1 && metadata_[target - 1].size + target_metadata.size <= MERGE_LIMIT) {
                Merge(target - 1, target);
                return;
            }
            if (target < block_count_ - 1 &&
                metadata_[target + 1].size + target_metadata.size <= MERGE_LIMIT) {
                Merge(target, target + 1);
                return;
            }
        }
    }
}

template <class KEY, class VALUE, std::size_t Capacity>
bool BlockList<KEY, VALUE, Capacity>::Exist(const Data<KEY, VALUE>& val) {
    if (block_count_ == 0) {
        return false;
    }
    std::size_t target = find_target_metadata(val);

    MetaData& target_metadata = metadata_[target];

    Block data = data_manager_.read<Block>(target_metadata.offset);
    std::size_t size = target_metadata.size;

    std::size_t left_ = 0;
    std::size_t right_ = size;

    while (left_ < right_) {
        std::size_t mid_ = left_ + (right_ - left_) / 2;
        const Data<KEY, VALUE>& mid_data = data[mid_];

        if (mid_data < val) {
            left_ = mid_ + 1;
        } else if (mid_data == val) {
            return true;
        } else {
            right_ = mid_;
        }
    }

    return false;
}

template <class KEY, class VALUE, std::size_t Capacity>
std::vector<VALUE> BlockList<KEY, VALUE, Capacity>::Find(const KEY& key) {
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
        Block data = data_manager_.read<Block>(target_metadata.offset);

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

template <class KEY, class VALUE, std::size_t Capacity>
void BlockList<KEY, VALUE, Capacity>::Modify(const Data<KEY, VALUE>& old_val,
                                             const Data<KEY, VALUE>& new_val) {

    if (Exist(old_val)) {
        Erase(old_val);
        Insert(new_val);
    }
}

} // namespace database
