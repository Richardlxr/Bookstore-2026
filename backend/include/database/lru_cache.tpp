#pragma once
#include "lru_cache.h"
#include <utility>

namespace database {

// ==================== Constructor & Destructor ====================

template <class KEY, class VALUE>
LRUCache<KEY, VALUE>::LRUCache(std::function<void(const KEY&, const VALUE&)> write_back,
                               std::size_t capacity)
    : capacity_(capacity), write_back_(std::move(write_back)) {}

template <class KEY, class VALUE> LRUCache<KEY, VALUE>::~LRUCache() { clear(); }

// ==================== Internal Helpers ====================

template <class KEY, class VALUE> void LRUCache<KEY, VALUE>::evict() {
    if (cache_.empty()) {
        return;
    }

    erase(cache_.back().key);
}

// ==================== Modifiers ====================

template <class KEY, class VALUE>
void LRUCache<KEY, VALUE>::insert(const KEY& key, const VALUE& value, bool dirty) {
    auto it = index_.find(key);
    if (it != index_.end()) {
        return;
    }

    CacheNode new_node;
    new_node.key = key;
    new_node.value = value;
    new_node.is_dirty = dirty;

    if (cache_.size() == capacity_) {
        evict();
    }
    auto new_it = cache_.insert(cache_.begin(), new_node);

    index_[key] = new_it;
}

template <class KEY, class VALUE> void LRUCache<KEY, VALUE>::erase(const KEY& key) {
    auto it = index_.find(key);
    if (it == index_.end()) {
        return;
    }

    auto target = it->second;

    if (target->is_dirty) {
        write_back_(target->key, target->value);
    }

    cache_.erase(target);
    index_.erase(it);
}

template <class KEY, class VALUE> void LRUCache<KEY, VALUE>::discard(const KEY& key) {
    auto it = index_.find(key);
    if (it == index_.end()) {
        return;
    }

    cache_.erase(it->second);
    index_.erase(it);
}

template <class KEY, class VALUE> void LRUCache<KEY, VALUE>::clear() {
    flush();
    cache_.clear();
    index_.clear();
}

// ==================== Lookup ====================

template <class KEY, class VALUE> const VALUE* LRUCache<KEY, VALUE>::find(const KEY& key) {
    auto it = index_.find(key);

    if (it == index_.end()) {
        return nullptr;
    }

    auto target = it->second;
    cache_.splice(cache_.begin(), cache_, target);

    return &target->value;
}

template <class KEY, class VALUE> VALUE* LRUCache<KEY, VALUE>::find_mutable(const KEY& key) {
    auto it = index_.find(key);

    if (it == index_.end()) {
        return nullptr;
    }

    auto target = it->second;
    cache_.splice(cache_.begin(), cache_, target);

    target->is_dirty = true;

    return &target->value;
}

// ==================== Persistence ====================

template <class KEY, class VALUE> void LRUCache<KEY, VALUE>::flush() {
    for (auto& entry : cache_) {
        if (entry.is_dirty) {
            write_back_(entry.key, entry.value);
            entry.is_dirty = false;
        }
    }
}

} // namespace database
