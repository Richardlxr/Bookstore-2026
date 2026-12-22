#pragma once
#include <cstddef>
#include <functional>
#include <list>
#include <unordered_map>

namespace database {

/**
 * @brief Write-back Least Recently Used (LRU) in-memory cache
 *
 * Maintains cached entries in a doubly linked list ordered from most recently used
 * (front) to least recently used (back), paired with a hash map for O(1) average-time
 * lookup, insertion, and removal. Dirty entries are persisted via a user-supplied
 * write-back callback on eviction, erasure, clear, explicit flush, or destruction.
 *
 * @tparam KEY Key type (must be hashable and equality-comparable for std::unordered_map)
 * @tparam VALUE Cached value type
 */
template <class KEY, class VALUE> class LRUCache {
private:
    /**
     * @brief Cached node storing a key-value pair and its dirty state
     */
    struct CacheNode {
        KEY key;              ///< Cache entry key
        VALUE value;          ///< Cached value payload
        bool is_dirty = true; ///< Whether this entry has pending changes to write back
    };

    using Cache = std::list<CacheNode>; ///< Doubly linked list ordered MRU (front) to LRU (back)
    using Iterator = typename Cache::iterator; ///< List iterator stored in the hash index

    Cache cache_{};                             ///< Cached entries in recency order
    std::unordered_map<KEY, Iterator> index_{}; ///< Hash index mapping keys to list iterators

    std::size_t capacity_; ///< Maximum number of entries retained in the cache

    std::function<void(const KEY&, const VALUE&)>
        write_back_; ///< Callback invoked to persist dirty entries

    /**
     * @brief Evict the least recently used entry from the cache
     *
     * Persists the evicted entry via @p write_back_ if it is dirty. Has no effect if the cache
     * is empty.
     */
    void evict();

public:
    /**
     * @brief Construct an empty LRU cache with a write-back callback and capacity limit
     *
     * @param write_back Callback invoked with `(key, value)` when a dirty entry is written back
     * @param capacity Maximum number of entries retained in the cache (defaults to 128)
     */
    explicit LRUCache(std::function<void(const KEY&, const VALUE&)> write_back,
                      std::size_t capacity = 128);

    LRUCache(const LRUCache& other) = delete;
    LRUCache(LRUCache&& other) = delete;
    LRUCache& operator=(const LRUCache& other) = delete;
    LRUCache& operator=(const LRUCache&& other) = delete;

    /**
     * @brief Destroy the cache after flushing any remaining dirty entries
     *
     * Calls clear() to persist all dirty entries via @p write_back_ before destruction.
     * Callers must ensure any state referenced by @p write_back_ outlives the cache.
     */
    ~LRUCache();

    /**
     * @brief Insert a key-value entry into the cache as the most recently used item
     *
     * If @p key is already present, no new entry is inserted. When the cache is at capacity,
     * the least recently used entry is evicted before insertion.
     *
     * @param key Key to insert
     * @param value Value associated with @p key
     * @param dirty Initial dirty state of the entry (defaults to false)
     */
    void insert(const KEY& key, const VALUE& value, bool dirty = false);

    /**
     * @brief Remove the entry associated with @p key, writing it back if dirty
     *
     * Has no effect if @p key is not present in the cache.
     *
     * @param key Key to remove
     */
    void erase(const KEY& key);

    /**
     * @brief Remove the entry associated with @p key without invoking write-back
     *
     * Has no effect if @p key is not present in the cache.
     *
     * @param key Key to discard
     */
    void discard(const KEY& key);

    /**
     * @brief Flush all dirty entries and remove all entries from the cache
     */
    void clear();

    /**
     * @brief Look up @p key for read-only access and promote it to most recently used on hit
     *
     * Does not modify the entry's dirty state.
     *
     * @param key Key to query
     * @return Const pointer to the cached value if found, or nullptr on a cache miss
     */
    const VALUE* find(const KEY& key);

    /**
     * @brief Look up @p key for mutable access, promote it to most recently used, and mark it dirty
     *
     * @param key Key to query
     * @return Mutable pointer to the cached value if found, or nullptr on a cache miss
     */
    VALUE* find_mutable(const KEY& key);

    /**
     * @brief Write back all dirty entries currently in the cache and mark them clean
     */
    void flush();
};

} // namespace database

#include "lru_cache.tpp"
