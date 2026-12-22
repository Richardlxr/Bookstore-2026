#include "database/lru_cache.h"

#include <algorithm>
#include <array>
#include <functional>
#include <gtest/gtest.h>
#include <ios>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

struct SamplePage {
    int page_id{0};
    std::array<int, 4> payload{};

    bool operator==(const SamplePage&) const = default;
};

template <class KEY, class VALUE> struct WriteBackRecorder {
    std::vector<std::pair<KEY, VALUE>> records;

    std::function<void(const KEY&, const VALUE&)> callback() {
        return [this](const KEY& key, const VALUE& value) { records.emplace_back(key, value); };
    }
};

// ==================== Basic Operations ====================

TEST(LRUCacheTest, EmptyCacheOperationsAreNoOps) {
    using CacheType = database::LRUCache<int, std::string>;
    static_assert(!std::is_copy_constructible_v<CacheType>);
    static_assert(!std::is_copy_assignable_v<CacheType>);
    static_assert(!std::is_move_constructible_v<CacheType>);

    WriteBackRecorder<int, std::string> recorder;
    CacheType cache(recorder.callback(), 4);

    EXPECT_EQ(cache.find(1), nullptr);
    EXPECT_EQ(cache.find(0), nullptr);
    EXPECT_EQ(cache.find_mutable(1), nullptr);

    // Mutating operations on an empty cache should be safe no-ops without write-backs.
    cache.erase(1);
    cache.discard(1);
    cache.flush();
    cache.clear();
    EXPECT_TRUE(recorder.records.empty());
    EXPECT_EQ(cache.find(1), nullptr);

    cache.insert(42, "answer");
    const auto* found = cache.find(42);
    ASSERT_NE(found, nullptr);
    EXPECT_EQ(*found, "answer");
    EXPECT_TRUE(recorder.records.empty());
}

TEST(LRUCacheTest, InsertAndFindBasicHitAndMiss) {
    WriteBackRecorder<int, std::string> recorder;
    database::LRUCache<int, std::string> cache(recorder.callback(), 4);

    static_assert(std::is_same_v<decltype(cache.find(1)), const std::string*>);
    static_assert(std::is_same_v<decltype(cache.find_mutable(1)), std::string*>);

    cache.insert(1, "alpha");
    cache.insert(2, "beta", false);
    cache.insert(3, "gamma", true);

    const auto* v1 = cache.find(1);
    const auto* v2 = cache.find(2);
    const auto* v3 = cache.find(3);
    ASSERT_NE(v1, nullptr);
    ASSERT_NE(v2, nullptr);
    ASSERT_NE(v3, nullptr);
    EXPECT_EQ(*v1, "alpha");
    EXPECT_EQ(*v2, "beta");
    EXPECT_EQ(*v3, "gamma");

    EXPECT_EQ(cache.find(4), nullptr);
    EXPECT_EQ(cache.find(-1), nullptr);
    EXPECT_EQ(cache.find_mutable(4), nullptr);
    EXPECT_TRUE(recorder.records.empty());
}

TEST(LRUCacheTest, DefaultCleanInsertSkipsWriteBackUnlessMarkedDirty) {
    WriteBackRecorder<int, std::string> recorder;
    database::LRUCache<int, std::string> cache(recorder.callback(), 3);

    // Two-argument insert defaults dirty to false; explicit false behaves identically.
    cache.insert(1, "one");
    cache.insert(2, "two");
    cache.insert(3, "three", false);

    cache.flush();
    EXPECT_TRUE(recorder.records.empty());

    // Promote key 1 via read-only find (still clean); key 2 is now LRU.
    const auto* v1 = cache.find(1);
    ASSERT_NE(v1, nullptr);
    EXPECT_EQ(*v1, "one");

    // Evicting clean key 2 must not trigger write-back.
    cache.insert(4, "four");
    EXPECT_EQ(cache.find(2), nullptr);
    EXPECT_TRUE(recorder.records.empty());

    // Erasing clean key 3 and clearing remaining clean entries must not trigger write-back.
    cache.erase(3);
    EXPECT_EQ(cache.find(3), nullptr);
    EXPECT_TRUE(recorder.records.empty());

    cache.clear();
    EXPECT_TRUE(recorder.records.empty());

    // Mixing clean (default) and explicitly dirty inserts: only dirty entries write back on flush.
    cache.insert(10, "clean_ten");
    cache.insert(20, "dirty_twenty", true);
    cache.flush();
    EXPECT_EQ(recorder.records, (std::vector<std::pair<int, std::string>>{{20, "dirty_twenty"}}));

    // Mutating a default-clean entry via find_mutable marks it dirty and persists on erase.
    recorder.records.clear();
    auto* v10 = cache.find_mutable(10);
    ASSERT_NE(v10, nullptr);
    *v10 = "mutated_ten";
    cache.erase(10);
    EXPECT_EQ(recorder.records, (std::vector<std::pair<int, std::string>>{{10, "mutated_ten"}}));
}

TEST(LRUCacheTest, FindIsReadOnlyWhileFindMutableMarksDirtyAndPersistsMutation) {
    WriteBackRecorder<std::streamoff, SamplePage> recorder;
    database::LRUCache<std::streamoff, SamplePage> cache(recorder.callback(), 4);

    // Default clean inserts model pages loaded from disk.
    cache.insert(0, SamplePage{1, {1, 2, 3, 4}});
    cache.insert(4096, SamplePage{2, {5, 6, 7, 8}});

    // Read-only find must not dirty clean entries.
    const auto* untouched = cache.find(0);
    ASSERT_NE(untouched, nullptr);
    EXPECT_EQ(*untouched, (SamplePage{1, {1, 2, 3, 4}}));
    cache.flush();
    EXPECT_TRUE(recorder.records.empty());

    // Mutable lookup marks the clean entry dirty and persists the in-place update.
    auto* page = cache.find_mutable(4096);
    ASSERT_NE(page, nullptr);
    page->payload[0] = 99;

    const auto* reloaded = cache.find(4096);
    ASSERT_NE(reloaded, nullptr);
    EXPECT_EQ(*reloaded, (SamplePage{2, {99, 6, 7, 8}}));

    cache.erase(4096);
    ASSERT_EQ(recorder.records.size(), 1U);
    EXPECT_EQ(recorder.records[0].first, 4096);
    EXPECT_EQ(recorder.records[0].second, (SamplePage{2, {99, 6, 7, 8}}));

    // Clean entry at offset 0 should still skip write-back on erase.
    cache.erase(0);
    EXPECT_EQ(recorder.records.size(), 1U);
}

TEST(LRUCacheTest, DuplicateInsertPreservesExistingEntryWithoutEvictionOrWriteBack) {
    WriteBackRecorder<int, std::string> recorder;
    database::LRUCache<int, std::string> cache(recorder.callback(), 2);

    cache.insert(1, "original_clean", false);
    cache.insert(2, "original_dirty", true);

    // Inserting already-cached keys with different dirty flags must keep original values,
    // keep original dirty states, and avoid evicting other entries.
    cache.insert(1, "ignored_dirty", true);
    cache.insert(2, "ignored_clean", false);

    EXPECT_TRUE(recorder.records.empty());
    const auto* v1 = cache.find(1);
    const auto* v2 = cache.find(2);
    ASSERT_NE(v1, nullptr);
    ASSERT_NE(v2, nullptr);
    EXPECT_EQ(*v1, "original_clean");
    EXPECT_EQ(*v2, "original_dirty");

    cache.flush();
    EXPECT_EQ(recorder.records, (std::vector<std::pair<int, std::string>>{{2, "original_dirty"}}));
}

// ==================== LRU Eviction & Recency Promotion ====================

TEST(LRUCacheTest, EvictsLeastRecentlyUsedAndWritesBackWhenCapacityExceeded) {
    WriteBackRecorder<int, int> recorder;
    database::LRUCache<int, int> cache(recorder.callback(), 3);

    cache.insert(1, 10, true);
    cache.insert(2, 20, true);
    cache.insert(3, 30, true);
    EXPECT_TRUE(recorder.records.empty());

    // Capacity is 3: inserting key 4 must evict and write back dirty key 1 (LRU).
    cache.insert(4, 40, true);

    ASSERT_EQ(recorder.records.size(), 1U);
    EXPECT_EQ(recorder.records[0], (std::pair<int, int>{1, 10}));
    EXPECT_EQ(cache.find(1), nullptr);

    const auto* v2 = cache.find(2);
    const auto* v3 = cache.find(3);
    const auto* v4 = cache.find(4);
    ASSERT_NE(v2, nullptr);
    ASSERT_NE(v3, nullptr);
    ASSERT_NE(v4, nullptr);
    EXPECT_EQ(*v2, 20);
    EXPECT_EQ(*v3, 30);
    EXPECT_EQ(*v4, 40);

    // The three lookups above leave key 2 as the LRU entry (order MRU->LRU: 4, 3, 2).
    cache.insert(5, 50, true);

    ASSERT_EQ(recorder.records.size(), 2U);
    EXPECT_EQ(recorder.records[1], (std::pair<int, int>{2, 20}));
    EXPECT_EQ(cache.find(2), nullptr);

    ASSERT_NE(cache.find(3), nullptr);
    ASSERT_NE(cache.find(4), nullptr);
    ASSERT_NE(cache.find(5), nullptr);
    EXPECT_EQ(*cache.find(3), 30);
    EXPECT_EQ(*cache.find(4), 40);
    EXPECT_EQ(*cache.find(5), 50);
}

TEST(LRUCacheTest, FindAndFindMutablePromoteEntryToMostRecentlyUsed) {
    WriteBackRecorder<int, std::string> recorder;
    database::LRUCache<int, std::string> cache(recorder.callback(), 3);

    cache.insert(1, "one", true);
    cache.insert(2, "two", true);
    cache.insert(3, "three", true);

    // Promote key 1 to MRU via read-only find; key 2 becomes the new LRU entry.
    const auto* v1 = cache.find(1);
    ASSERT_NE(v1, nullptr);
    EXPECT_EQ(*v1, "one");

    cache.insert(4, "four", true);

    ASSERT_EQ(recorder.records.size(), 1U);
    EXPECT_EQ(recorder.records[0], (std::pair<int, std::string>{2, "two"}));
    EXPECT_EQ(cache.find(2), nullptr);
    ASSERT_NE(cache.find(1), nullptr);
    ASSERT_NE(cache.find(3), nullptr);
    ASSERT_NE(cache.find(4), nullptr);
    EXPECT_EQ(*cache.find(1), "one");
    EXPECT_EQ(*cache.find(3), "three");
    EXPECT_EQ(*cache.find(4), "four");

    // Promote key 1 (currently LRU after lookups 1->3->4) to MRU via find_mutable.
    auto* v1_mut = cache.find_mutable(1);
    ASSERT_NE(v1_mut, nullptr);
    *v1_mut = "one_mut";

    cache.insert(5, "five", true); // Key 3 is now LRU and must be evicted.
    ASSERT_EQ(recorder.records.size(), 2U);
    EXPECT_EQ(recorder.records[1], (std::pair<int, std::string>{3, "three"}));
    EXPECT_EQ(cache.find(3), nullptr);
    ASSERT_NE(cache.find(1), nullptr);
    EXPECT_EQ(*cache.find(1), "one_mut");

    // Repeatedly finding the current MRU element should remain stable.
    WriteBackRecorder<int, int> small_recorder;
    database::LRUCache<int, int> small_cache(small_recorder.callback(), 2);
    small_cache.insert(10, 100, true);
    small_cache.insert(20, 200, true);

    ASSERT_NE(small_cache.find(20), nullptr);
    EXPECT_EQ(*small_cache.find(20), 200);
    ASSERT_NE(small_cache.find_mutable(20), nullptr);
    EXPECT_EQ(*small_cache.find(20), 200);

    small_cache.insert(30, 300, true);
    ASSERT_EQ(small_recorder.records.size(), 1U);
    EXPECT_EQ(small_recorder.records[0], (std::pair<int, int>{10, 100}));
    EXPECT_EQ(small_cache.find(10), nullptr);
    ASSERT_NE(small_cache.find(20), nullptr);
    ASSERT_NE(small_cache.find(30), nullptr);
    EXPECT_EQ(*small_cache.find(20), 200);
    EXPECT_EQ(*small_cache.find(30), 300);
}

TEST(LRUCacheTest, CapacityOneEvictsOnEveryNewInsert) {
    WriteBackRecorder<int, int> recorder;
    database::LRUCache<int, int> cache(recorder.callback(), 1);

    cache.insert(1, 10, true);
    ASSERT_NE(cache.find(1), nullptr);
    EXPECT_EQ(*cache.find(1), 10);
    EXPECT_TRUE(recorder.records.empty());

    cache.insert(2, 20, true);
    EXPECT_EQ(cache.find(1), nullptr);
    ASSERT_EQ(recorder.records.size(), 1U);
    EXPECT_EQ(recorder.records[0], (std::pair<int, int>{1, 10}));
    ASSERT_NE(cache.find(2), nullptr);
    EXPECT_EQ(*cache.find(2), 20);

    // Repeated hit on the sole entry should preserve it without write-back.
    ASSERT_NE(cache.find(2), nullptr);
    EXPECT_EQ(*cache.find(2), 20);
    EXPECT_EQ(recorder.records.size(), 1U);

    cache.erase(2);
    EXPECT_EQ(cache.find(2), nullptr);
    ASSERT_EQ(recorder.records.size(), 2U);
    EXPECT_EQ(recorder.records[1], (std::pair<int, int>{2, 20}));

    // Clean insert followed by eviction should not trigger write-back.
    cache.insert(3, 30);
    ASSERT_NE(cache.find(3), nullptr);
    EXPECT_EQ(*cache.find(3), 30);
    cache.insert(4, 40, true);
    EXPECT_EQ(cache.find(3), nullptr);
    ASSERT_NE(cache.find(4), nullptr);
    EXPECT_EQ(*cache.find(4), 40);
    EXPECT_EQ(recorder.records.size(), 2U);
}

// ==================== Erase, Discard, Flush & Clear ====================

TEST(LRUCacheTest, EraseWritesBackDirtyEntryAndFreesCapacity) {
    WriteBackRecorder<int, int> recorder;
    database::LRUCache<int, int> cache(recorder.callback(), 3);

    cache.insert(1, 10, true);
    cache.insert(2, 20, true);
    cache.insert(3, 30, false);

    cache.erase(2);
    EXPECT_EQ(cache.find(2), nullptr);
    ASSERT_EQ(recorder.records.size(), 1U);
    EXPECT_EQ(recorder.records[0], (std::pair<int, int>{2, 20}));

    // Erasing non-existent or already-erased keys should not trigger write-back.
    cache.erase(999);
    cache.erase(2);
    EXPECT_EQ(recorder.records.size(), 1U);

    // Since key 2 was removed, inserting key 4 fits within capacity 3 without eviction.
    cache.insert(4, 40, true);
    EXPECT_EQ(recorder.records.size(), 1U);

    ASSERT_NE(cache.find(1), nullptr);
    ASSERT_NE(cache.find(3), nullptr);
    ASSERT_NE(cache.find(4), nullptr);
    EXPECT_EQ(*cache.find(1), 10);
    EXPECT_EQ(*cache.find(3), 30);
    EXPECT_EQ(*cache.find(4), 40);

    // Erase remaining entries: dirty keys 4 and 1 write back; clean key 3 skips write-back.
    cache.erase(4);
    cache.erase(1);
    cache.erase(3);
    EXPECT_EQ(recorder.records, (std::vector<std::pair<int, int>>{{2, 20}, {4, 40}, {1, 10}}));
    EXPECT_EQ(cache.find(1), nullptr);
    EXPECT_EQ(cache.find(3), nullptr);
    EXPECT_EQ(cache.find(4), nullptr);

    cache.insert(10, 100);
    cache.insert(20, 200);
    cache.insert(30, 300);
    EXPECT_EQ(recorder.records.size(), 3U);
    ASSERT_NE(cache.find(10), nullptr);
    ASSERT_NE(cache.find(20), nullptr);
    ASSERT_NE(cache.find(30), nullptr);
    EXPECT_EQ(*cache.find(10), 100);
    EXPECT_EQ(*cache.find(20), 200);
    EXPECT_EQ(*cache.find(30), 300);
}

TEST(LRUCacheTest, DiscardRemovesEntryWithoutWriteBackAndFreesCapacity) {
    WriteBackRecorder<int, int> recorder;
    database::LRUCache<int, int> cache(recorder.callback(), 3);

    cache.insert(1, 10, true);
    cache.insert(2, 20, true);
    cache.insert(3, 30, true);

    cache.discard(2);
    EXPECT_EQ(cache.find(2), nullptr);
    EXPECT_TRUE(recorder.records.empty());

    // Discarding missing or already-discarded keys should be safe no-ops.
    cache.discard(999);
    cache.discard(2);
    EXPECT_TRUE(recorder.records.empty());

    // Inserting key 4 should use the freed slot without evicting key 1 or key 3.
    cache.insert(4, 40, true);
    EXPECT_TRUE(recorder.records.empty());

    ASSERT_NE(cache.find(1), nullptr);
    ASSERT_NE(cache.find(3), nullptr);
    ASSERT_NE(cache.find(4), nullptr);
    EXPECT_EQ(*cache.find(1), 10);
    EXPECT_EQ(*cache.find(3), 30);
    EXPECT_EQ(*cache.find(4), 40);
}

TEST(LRUCacheTest, FlushWritesBackDirtyEntriesOnceAndMarksClean) {
    WriteBackRecorder<int, int> recorder;
    database::LRUCache<int, int> cache(recorder.callback(), 3);

    cache.insert(1, 10, true);
    cache.insert(2, 20, false);
    cache.insert(3, 30, true);

    cache.flush();

    auto flushed = recorder.records;
    std::sort(flushed.begin(), flushed.end());
    EXPECT_EQ(flushed, (std::vector<std::pair<int, int>>{{1, 10}, {3, 30}}));

    // Entries remain resident in the cache after flush (ascending reads leave key 1 as LRU).
    ASSERT_NE(cache.find(1), nullptr);
    ASSERT_NE(cache.find(2), nullptr);
    ASSERT_NE(cache.find(3), nullptr);
    EXPECT_EQ(*cache.find(1), 10);
    EXPECT_EQ(*cache.find(2), 20);
    EXPECT_EQ(*cache.find(3), 30);

    // Flushing again, evicting a clean entry, or erasing a clean entry must not write back again.
    recorder.records.clear();
    cache.flush();
    EXPECT_TRUE(recorder.records.empty());

    cache.insert(4, 40, true); // Evicts clean key 1 without write-back.
    EXPECT_EQ(cache.find(1), nullptr);
    EXPECT_TRUE(recorder.records.empty());

    cache.erase(2); // Removes clean key 2 without write-back.
    EXPECT_EQ(cache.find(2), nullptr);
    EXPECT_TRUE(recorder.records.empty());

    // Mutating remaining clean key 3 via find_mutable marks it dirty alongside newly inserted 4.
    auto* p3 = cache.find_mutable(3);
    ASSERT_NE(p3, nullptr);
    *p3 = 300;

    cache.flush();

    flushed = recorder.records;
    std::sort(flushed.begin(), flushed.end());
    EXPECT_EQ(flushed, (std::vector<std::pair<int, int>>{{3, 300}, {4, 40}}));
}

TEST(LRUCacheTest, ClearFlushesDirtyEntriesAndRestoresCapacity) {
    WriteBackRecorder<int, int> recorder;
    database::LRUCache<int, int> cache(recorder.callback(), 3);

    cache.insert(1, 10, true);
    cache.insert(2, 20, true);
    cache.insert(3, 30, false);

    // Flush to clean state, then re-dirty only key 2 before clearing.
    cache.flush();
    ASSERT_EQ(recorder.records.size(), 2U);
    recorder.records.clear();

    auto* p2 = cache.find_mutable(2);
    ASSERT_NE(p2, nullptr);
    *p2 = 200;

    cache.clear();
    EXPECT_EQ(recorder.records, (std::vector<std::pair<int, int>>{{2, 200}}));
    EXPECT_EQ(cache.find(1), nullptr);
    EXPECT_EQ(cache.find(2), nullptr);
    EXPECT_EQ(cache.find(3), nullptr);

    // All capacity slots should be available again, including for previously cached keys.
    recorder.records.clear();
    cache.insert(1, 100, true);
    cache.insert(4, 400, false);
    cache.insert(5, 500, true);
    EXPECT_TRUE(recorder.records.empty());

    ASSERT_NE(cache.find(1), nullptr);
    ASSERT_NE(cache.find(4), nullptr);
    ASSERT_NE(cache.find(5), nullptr);
    EXPECT_EQ(*cache.find(1), 100);
    EXPECT_EQ(*cache.find(4), 400);
    EXPECT_EQ(*cache.find(5), 500);

    // Clearing again should flush only the two dirty entries (1 and 5).
    cache.clear();
    auto flushed = recorder.records;
    std::sort(flushed.begin(), flushed.end());
    EXPECT_EQ(flushed, (std::vector<std::pair<int, int>>{{1, 100}, {5, 500}}));
    EXPECT_EQ(cache.find(1), nullptr);
    EXPECT_EQ(cache.find(4), nullptr);
    EXPECT_EQ(cache.find(5), nullptr);
}

TEST(LRUCacheTest, ReinsertEvictedOrDiscardedKeyStoresNewValue) {
    WriteBackRecorder<int, std::string> recorder;
    database::LRUCache<int, std::string> cache(recorder.callback(), 2);

    cache.insert(1, "v1", true);
    cache.insert(2, "v2", true);
    cache.insert(3, "v3", true); // Evicts dirty key 1.
    EXPECT_EQ(cache.find(1), nullptr);

    cache.insert(1, "v1_new", true); // Evicts dirty key 2.
    EXPECT_EQ(cache.find(2), nullptr);
    ASSERT_EQ(recorder.records.size(), 2U);
    EXPECT_EQ(recorder.records[0], (std::pair<int, std::string>{1, "v1"}));
    EXPECT_EQ(recorder.records[1], (std::pair<int, std::string>{2, "v2"}));

    ASSERT_NE(cache.find(1), nullptr);
    ASSERT_NE(cache.find(3), nullptr);
    EXPECT_EQ(*cache.find(1), "v1_new");
    EXPECT_EQ(*cache.find(3), "v3");

    cache.discard(3);
    EXPECT_EQ(cache.find(3), nullptr);
    EXPECT_EQ(recorder.records.size(), 2U);

    cache.insert(3, "v3_new", false);
    ASSERT_NE(cache.find(3), nullptr);
    ASSERT_NE(cache.find(1), nullptr);
    EXPECT_EQ(*cache.find(3), "v3_new");
    EXPECT_EQ(*cache.find(1), "v1_new");
}

// ==================== Larger Capacity & Mixed Sequences ====================

TEST(LRUCacheTest, DefaultCapacity128AndCompositeTypes) {
    WriteBackRecorder<std::string, SamplePage> recorder;
    database::LRUCache<std::string, SamplePage> cache(recorder.callback());

    for (int i = 0; i < 128; ++i) {
        cache.insert("page_" + std::to_string(i), SamplePage{i, {i, i + 1, i + 2, i + 3}}, true);
    }
    EXPECT_TRUE(recorder.records.empty());

    // Querying 0..127 in ascending order verifies all 128 entries fit and leaves page_0 as LRU.
    for (int i = 0; i < 128; ++i) {
        const auto* page = cache.find("page_" + std::to_string(i));
        ASSERT_NE(page, nullptr) << "Expected page_" << i << " to remain cached at capacity 128";
        EXPECT_EQ(*page, (SamplePage{i, {i, i + 1, i + 2, i + 3}}));
    }

    // Inserting the 129th distinct key must evict and write back page_0.
    cache.insert("page_128", SamplePage{128, {128, 129, 130, 131}}, true);
    EXPECT_EQ(cache.find("page_0"), nullptr);
    ASSERT_EQ(recorder.records.size(), 1U);
    EXPECT_EQ(recorder.records[0].first, "page_0");
    EXPECT_EQ(recorder.records[0].second, (SamplePage{0, {0, 1, 2, 3}}));

    for (int i = 1; i <= 128; ++i) {
        const auto* page = cache.find("page_" + std::to_string(i));
        ASSERT_NE(page, nullptr) << "Expected page_" << i << " to remain cached after 129th insert";
        EXPECT_EQ(*page, (SamplePage{i, {i, i + 1, i + 2, i + 3}}));
    }
}

TEST(LRUCacheTest, InterleavedOperationsMaintainRecencyAndWriteBackContracts) {
    WriteBackRecorder<int, int> recorder;
    database::LRUCache<int, int> cache(recorder.callback(), 4);

    cache.insert(1, 10, false); // Clean initially; later mutated via find_mutable.
    cache.insert(2, 20, true);
    cache.insert(3, 30, false); // Clean; later evicted without write-back.
    cache.insert(4, 40, true);
    // MRU -> LRU: [4(D), 3(C), 2(D), 1(C)]

    auto* p1 = cache.find_mutable(1);
    ASSERT_NE(p1, nullptr);
    EXPECT_EQ(*p1, 10);
    *p1 = 100;
    // MRU -> LRU: [1(D), 4(D), 3(C), 2(D)]

    const auto* p3 = cache.find(3);
    ASSERT_NE(p3, nullptr);
    EXPECT_EQ(*p3, 30);
    // MRU -> LRU: [3(C), 1(D), 4(D), 2(D)]

    cache.insert(5, 50, true); // Evicts 2 (dirty) -> [5(D), 3(C), 1(D), 4(D)]
    EXPECT_EQ(cache.find(2), nullptr);

    cache.erase(1);             // Removes 1 (dirty, updated to 100) -> [5(D), 3(C), 4(D)]
    cache.insert(6, 60, false); // Fits without eviction -> [6(C), 5(D), 3(C), 4(D)]
    cache.discard(4);           // Discards 4 (dirty) without write-back -> [6(C), 5(D), 3(C)]
    cache.insert(7, 70, true);  // Fits without eviction -> [7(D), 6(C), 5(D), 3(C)]
    cache.insert(8, 80, true);  // Evicts 3 (clean, no write-back) -> [8(D), 7(D), 6(C), 5(D)]

    EXPECT_EQ(recorder.records, (std::vector<std::pair<int, int>>{{2, 20}, {1, 100}}));
    EXPECT_EQ(cache.find(1), nullptr);
    EXPECT_EQ(cache.find(2), nullptr);
    EXPECT_EQ(cache.find(3), nullptr);
    EXPECT_EQ(cache.find(4), nullptr);

    ASSERT_NE(cache.find(5), nullptr);
    ASSERT_NE(cache.find(6), nullptr);
    ASSERT_NE(cache.find(7), nullptr);
    ASSERT_NE(cache.find(8), nullptr);
    EXPECT_EQ(*cache.find(5), 50);
    EXPECT_EQ(*cache.find(6), 60);
    EXPECT_EQ(*cache.find(7), 70);
    EXPECT_EQ(*cache.find(8), 80);

    recorder.records.clear();
    cache.flush();
    auto flushed = recorder.records;
    std::sort(flushed.begin(), flushed.end());
    EXPECT_EQ(flushed, (std::vector<std::pair<int, int>>{{5, 50}, {7, 70}, {8, 80}}));

    recorder.records.clear();
    cache.flush();
    EXPECT_TRUE(recorder.records.empty());
}

// ==================== Destructor ====================

TEST(LRUCacheTest, DestructorFlushesOnlyRemainingDirtyEntries) {
    WriteBackRecorder<int, std::string> recorder;

    {
        database::LRUCache<int, std::string> cache(recorder.callback(), 6);
        cache.insert(1, "default_clean");
        cache.insert(2, "re_dirtied");
        cache.insert(3, "flushed_clean", true);
        cache.flush();
        ASSERT_EQ(recorder.records.size(), 1U);
        EXPECT_EQ(recorder.records[0], (std::pair<int, std::string>{3, "flushed_clean"}));
        recorder.records.clear();

        // Keep key 1 clean (even after read-only lookup).
        const auto* v1 = cache.find(1);
        ASSERT_NE(v1, nullptr);
        EXPECT_EQ(*v1, "default_clean");

        // Re-dirty key 2 via mutable lookup.
        auto* v2 = cache.find_mutable(2);
        ASSERT_NE(v2, nullptr);
        *v2 = "re_dirtied_updated";

        // Erase clean key 3 early (no write-back) and discard dirty key 4 (no write-back).
        cache.erase(3);
        cache.insert(4, "discarded_dirty", true);
        cache.discard(4);

        // Leave newly inserted dirty key 5 in the cache until destruction.
        cache.insert(5, "newly_inserted_dirty", true);
        EXPECT_TRUE(recorder.records.empty());
    }

    auto written = recorder.records;
    std::sort(written.begin(), written.end());
    EXPECT_EQ(written,
              (std::vector<std::pair<int, std::string>>{{2, "re_dirtied_updated"},
                                                        {5, "newly_inserted_dirty"}}));
}

TEST(LRUCacheTest, DestructorOnEmptyOrCleanCachePerformsNoWriteBack) {
    // Empty cache destruction should not trigger write-back.
    {
        WriteBackRecorder<int, int> recorder;
        {
            database::LRUCache<int, int> cache(recorder.callback(), 4);
        }
        EXPECT_TRUE(recorder.records.empty());
    }

    // Cache containing only default-clean entries should not write back on destroy.
    {
        WriteBackRecorder<int, int> recorder;
        {
            database::LRUCache<int, int> cache(recorder.callback(), 4);
            cache.insert(1, 10);
            cache.insert(2, 20, false);
            ASSERT_NE(cache.find(1), nullptr);
        }
        EXPECT_TRUE(recorder.records.empty());
    }

    // Already-flushed cache with no subsequent mutations should not write back again on destroy.
    {
        WriteBackRecorder<int, int> recorder;
        {
            database::LRUCache<int, int> cache(recorder.callback(), 4);
            cache.insert(1, 10, true);
            cache.insert(2, 20, true);
            cache.flush();
            ASSERT_EQ(recorder.records.size(), 2U);
            recorder.records.clear();

            ASSERT_NE(cache.find(1), nullptr);
        }
        EXPECT_TRUE(recorder.records.empty());
    }

    // Already-cleared cache should not write back again on destroy.
    {
        WriteBackRecorder<int, int> recorder;
        {
            database::LRUCache<int, int> cache(recorder.callback(), 4);
            cache.insert(1, 10, true);
            cache.clear();
            ASSERT_EQ(recorder.records.size(), 1U);
            recorder.records.clear();
        }
        EXPECT_TRUE(recorder.records.empty());
    }
}

} // namespace
