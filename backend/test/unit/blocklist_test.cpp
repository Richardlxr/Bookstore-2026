#include "database/blocklist.h"
#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <ios>
#include <string>

namespace fs = std::filesystem;

namespace database {

/**
 * @brief Test peer for read-only inspection of BlockList internal state
 *
 * Pair this with a forward declaration (`class BlockListTestPeer;`) in
 * `namespace database` and `friend class BlockListTestPeer;` inside `BlockList`.
 */
class BlockListTestPeer {
public:
    template <class KEY, class VALUE, std::size_t Capacity>
    static std::size_t block_count(const BlockList<KEY, VALUE, Capacity>& list) {
        return list.block_count_;
    }

    template <class KEY, class VALUE, std::size_t Capacity>
    static std::size_t metadata_count(const BlockList<KEY, VALUE, Capacity>& list) {
        return list.metadata_.size();
    }

    template <class KEY, class VALUE, std::size_t Capacity>
    static std::size_t metadata_entry_size(const BlockList<KEY, VALUE, Capacity>& list) {
        return list.metadata_size_;
    }

    template <class KEY, class VALUE, std::size_t Capacity>
    static const auto& metadata(const BlockList<KEY, VALUE, Capacity>& list) {
        return list.metadata_;
    }

    template <class KEY, class VALUE, std::size_t Capacity>
    static std::streamoff block_offset(const BlockList<KEY, VALUE, Capacity>& list,
                                       std::size_t index) {
        return list.metadata_.at(index).offset;
    }

    template <class KEY, class VALUE, std::size_t Capacity>
    static std::size_t block_size(const BlockList<KEY, VALUE, Capacity>& list, std::size_t index) {
        return list.metadata_.at(index).size;
    }

    template <class KEY, class VALUE, std::size_t Capacity>
    static const Data<KEY, VALUE>& block_max_data(const BlockList<KEY, VALUE, Capacity>& list,
                                                  std::size_t index) {
        return list.metadata_.at(index).max_data;
    }

    template <class KEY, class VALUE, std::size_t Capacity>
    static bool dirty_metadata(const BlockList<KEY, VALUE, Capacity>& list) {
        return list.dirty_metadata_;
    }

    template <class KEY, class VALUE, std::size_t Capacity>
    static const std::string& metadata_path(const BlockList<KEY, VALUE, Capacity>& list) {
        return list.metadata_path_;
    }

    template <class KEY, class VALUE, std::size_t Capacity>
    static const std::string& data_path(const BlockList<KEY, VALUE, Capacity>& list) {
        return list.data_path_;
    }
};

} // namespace database

/**
 * @brief Test fixture for database::BlockList unit tests
 *
 * Prepares an isolated temporary directory with fresh metadata and data file
 * paths before each test, and removes the directory after each test.
 */
class BlockListTest : public ::testing::Test {
protected:
    fs::path test_dir_;
    fs::path metadata_file_;
    fs::path data_file_;
    std::string metadata_path_;
    std::string data_path_;

    void SetUp() override {
        const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
        std::string test_name = info != nullptr ? info->name() : "default";

        test_dir_ = fs::temp_directory_path() / "bookstore_blocklist_test" / test_name;
        fs::remove_all(test_dir_);
        fs::create_directories(test_dir_);

        metadata_file_ = test_dir_ / "metadata.bin";
        data_file_ = test_dir_ / "data.bin";
        metadata_path_ = metadata_file_.string();
        data_path_ = data_file_.string();
    }

    void TearDown() override { fs::remove_all(test_dir_); }
};

// Tip: Use a small capacity (e.g., database::BlockList<int, int, 4>) in unit tests
// so Split / Merge / cross-block Find boundaries are easy to trigger and verify.
// Remove the "DISABLED_" prefix one test at a time as you implement each method.

using database::Data;

template <class KEY, class VALUE> struct TestMetaData {
    std::streamoff offset;
    std::size_t size;
    Data<KEY, VALUE> max_data;
};

TEST_F(BlockListTest, Initialization) {
    TestMetaData<char[61], int> test_metadata{};
    Data<char[61], int> test_data_1{};
    Data<char[61], int> test_data_2{};
    Data<char[61], int> null_test_data{};

    // 准备测试数据
    std::strcpy(test_data_1.key, "a");
    std::strcpy(test_data_2.key, "this is a test");

    test_data_1.value = 1;
    test_data_2.value = 2;

    // 准备 metadata
    test_metadata.offset = 0;
    test_metadata.size = 2;
    test_metadata.max_data = (test_data_2 > test_data_1) ? test_data_2 : test_data_1;

    // 写入 metadata 文件
    {
        std::ofstream metadata_file(metadata_path_, std::ios::binary | std::ios::trunc);

        ASSERT_TRUE(metadata_file.is_open()) << "Failed to open metadata file: " << metadata_path_;

        metadata_file.write(reinterpret_cast<const char*>(&test_metadata), sizeof(test_metadata));

        ASSERT_TRUE(metadata_file.good()) << "Failed to write metadata file";
    }

    // 写入 data 文件
    {
        std::ofstream data_file(data_path_, std::ios::binary | std::ios::trunc);

        ASSERT_TRUE(data_file.is_open()) << "Failed to open data file: " << data_path_;

        // 连续写入两个有效数据
        data_file.write(reinterpret_cast<const char*>(&test_data_1), sizeof(test_data_1));

        data_file.write(reinterpret_cast<const char*>(&test_data_2), sizeof(test_data_2));

        // 写入两个空数据，模拟剩余的存储空间
        data_file.write(reinterpret_cast<const char*>(&null_test_data), sizeof(null_test_data));

        data_file.write(reinterpret_cast<const char*>(&null_test_data), sizeof(null_test_data));

        ASSERT_TRUE(data_file.good()) << "Failed to write data file";
    }

    // NOTE:文件已经关闭，现在构造 BlockList,要先关文件是防止缓冲区没写进去
    database::BlockList<char[61], int> test_blocklist(metadata_path_, data_path_);

    // 验证 BlockList 初始化结果
    EXPECT_EQ(1, database::BlockListTestPeer::block_count(test_blocklist));

    EXPECT_EQ(1, database::BlockListTestPeer::metadata_count(test_blocklist));

    EXPECT_EQ(sizeof(test_metadata),
              database::BlockListTestPeer::metadata_entry_size(test_blocklist));

    const auto& metadata_vector = database::BlockListTestPeer::metadata(test_blocklist);

    EXPECT_EQ(1, metadata_vector.size());

    EXPECT_EQ(test_metadata.size, metadata_vector[0].size);

    EXPECT_STREQ(test_metadata.max_data.key, metadata_vector[0].max_data.key);
    EXPECT_EQ(test_metadata.max_data.value, metadata_vector[0].max_data.value);

    EXPECT_EQ(test_metadata.offset, metadata_vector[0].offset);

    EXPECT_EQ(0, database::BlockListTestPeer::block_offset(test_blocklist, 0));

    EXPECT_EQ(2, database::BlockListTestPeer::block_size(test_blocklist, 0));

    EXPECT_STREQ(test_data_2.key,
                 database::BlockListTestPeer::block_max_data(test_blocklist, 0).key);
    EXPECT_EQ(test_data_2.value,
              database::BlockListTestPeer::block_max_data(test_blocklist, 0).value);
}

TEST_F(BlockListTest, InsertAndExist) {
    database::BlockList<char[61], int> test_blocklist(metadata_path_, data_path_);

    ASSERT_EQ(0, database::BlockListTestPeer::block_count(test_blocklist));
    ASSERT_EQ(0, database::BlockListTestPeer::metadata_count(test_blocklist));

    // 准备测试数据
    TestMetaData<char[61], int> test_metadata{};
    Data<char[61], int> test_data_1{};
    Data<char[61], int> test_data_2{};
    Data<char[61], int> null_test_data{};

    std::strcpy(test_data_1.key, "a");
    std::strcpy(test_data_2.key, "this is a test");

    test_data_1.value = 1;
    test_data_2.value = 2;

    // 准备 metadata
    test_metadata.offset = 0;
    test_metadata.size = 2;
    test_metadata.max_data = (test_data_2 > test_data_1) ? test_data_2 : test_data_1;

    //  插入
    test_blocklist.Insert(test_data_2);
    test_blocklist.Insert(test_data_1);

    test_blocklist.flush();

    // 检查具体数据
    ASSERT_EQ(1, database::BlockListTestPeer::metadata_count(test_blocklist));
    ASSERT_EQ(1, database::BlockListTestPeer::block_count(test_blocklist));

    ASSERT_EQ(sizeof(test_metadata),
              database::BlockListTestPeer::metadata_entry_size(test_blocklist));

    const auto& metadata_vector = database::BlockListTestPeer::metadata(test_blocklist);

    EXPECT_EQ(1, metadata_vector.size());

    EXPECT_EQ(test_metadata.size, metadata_vector[0].size);

    EXPECT_STREQ(test_metadata.max_data.key, metadata_vector[0].max_data.key);
    EXPECT_EQ(test_metadata.max_data.value, metadata_vector[0].max_data.value);

    EXPECT_EQ(test_metadata.offset, metadata_vector[0].offset);

    EXPECT_EQ(0, database::BlockListTestPeer::block_offset(test_blocklist, 0));

    EXPECT_EQ(2, database::BlockListTestPeer::block_size(test_blocklist, 0));

    EXPECT_STREQ(test_data_2.key,
                 database::BlockListTestPeer::block_max_data(test_blocklist, 0).key);
    EXPECT_EQ(test_data_2.value,
              database::BlockListTestPeer::block_max_data(test_blocklist, 0).value);

    // 检查Exist
    ASSERT_TRUE(test_blocklist.Exist(test_data_2));
    ASSERT_TRUE(test_blocklist.Exist(test_data_1));
}

TEST_F(BlockListTest, DISABLED_FindMultiValue) {}

TEST_F(BlockListTest, Split) {
    database::BlockList<char[61], int, 4> test_blocklist(metadata_path_, data_path_);

    ASSERT_EQ(0, database::BlockListTestPeer::block_count(test_blocklist));
    ASSERT_EQ(0, database::BlockListTestPeer::metadata_count(test_blocklist));

    // 准备测试数据
    TestMetaData<char[61], int> test_metadata1{};
    TestMetaData<char[61], int> test_metadata2{};
    Data<char[61], int> test_data_1{};
    Data<char[61], int> test_data_2{};
    Data<char[61], int> test_data_3{};
    Data<char[61], int> test_data_4{};
    Data<char[61], int> null_test_data{};

    std::strcpy(test_data_1.key, "a");
    std::strcpy(test_data_2.key, "b");
    std::strcpy(test_data_3.key, "d");
    std::strcpy(test_data_4.key, "d");

    test_data_1.value = 1;
    test_data_2.value = 2;
    test_data_3.value = 3;
    test_data_4.value = 4;

    // 准备 metadata
    test_metadata1.offset = 0;
    test_metadata1.size = 2;
    test_metadata1.max_data = (test_data_2 > test_data_1) ? test_data_2 : test_data_1;

    test_metadata2.offset = 0 + sizeof(std::array<Data<char[61], int>, 4>);
    test_metadata2.size = 2;
    test_metadata2.max_data = (test_data_4 > test_data_3) ? test_data_4 : test_data_3;

    // 插入
    test_blocklist.Insert(test_data_4);
    test_blocklist.Insert(test_data_3);
    test_blocklist.Insert(test_data_2);
    test_blocklist.Insert(test_data_1);

    // 检查具体数据
    ASSERT_EQ(2, database::BlockListTestPeer::metadata_count(test_blocklist));
    ASSERT_EQ(2, database::BlockListTestPeer::block_count(test_blocklist));

    ASSERT_EQ(sizeof(test_metadata1),
              database::BlockListTestPeer::metadata_entry_size(test_blocklist));

    const auto& metadata_vector = database::BlockListTestPeer::metadata(test_blocklist);

    ASSERT_EQ(2, metadata_vector.size());

    EXPECT_EQ(2, metadata_vector[0].size);
    EXPECT_EQ(2, metadata_vector[1].size);

    EXPECT_STREQ(test_metadata1.max_data.key, metadata_vector[0].max_data.key);
    EXPECT_EQ(test_metadata1.max_data.value, metadata_vector[0].max_data.value);
    EXPECT_EQ(test_metadata1.offset, metadata_vector[0].offset);

    EXPECT_STREQ(test_metadata2.max_data.key, metadata_vector[1].max_data.key);
    EXPECT_EQ(test_metadata2.max_data.value, metadata_vector[1].max_data.value);
    EXPECT_EQ(test_metadata2.offset, metadata_vector[1].offset);

    EXPECT_STREQ(test_data_2.key,
                 database::BlockListTestPeer::block_max_data(test_blocklist, 0).key);
    EXPECT_EQ(test_data_2.value,
              database::BlockListTestPeer::block_max_data(test_blocklist, 0).value);

    EXPECT_STREQ(test_data_4.key,
                 database::BlockListTestPeer::block_max_data(test_blocklist, 1).key);
    EXPECT_EQ(test_data_4.value,
              database::BlockListTestPeer::block_max_data(test_blocklist, 1).value);
}

TEST_F(BlockListTest, EraseAndMerge) {
    database::BlockList<char[61], int, 4> test_blocklist(metadata_path_, data_path_);

    ASSERT_EQ(0, database::BlockListTestPeer::block_count(test_blocklist));
    ASSERT_EQ(0, database::BlockListTestPeer::metadata_count(test_blocklist));

    // 准备测试数据
    TestMetaData<char[61], int> test_metadata1{};
    TestMetaData<char[61], int> test_metadata2{};
    Data<char[61], int> test_data_1{};
    Data<char[61], int> test_data_2{};
    Data<char[61], int> test_data_3{};
    Data<char[61], int> test_data_4{};
    Data<char[61], int> null_test_data{};

    std::strcpy(test_data_1.key, "a");
    std::strcpy(test_data_2.key, "b");
    std::strcpy(test_data_3.key, "d");
    std::strcpy(test_data_4.key, "d");

    test_data_1.value = 1;
    test_data_2.value = 2;
    test_data_3.value = 3;
    test_data_4.value = 4;

    // 准备 metadata
    test_metadata1.offset = 0;
    test_metadata1.size = 2;
    test_metadata1.max_data = (test_data_2 > test_data_1) ? test_data_2 : test_data_1;

    test_metadata2.offset = 0 + sizeof(std::array<Data<char[61], int>, 4>);
    test_metadata2.size = 2;
    test_metadata2.max_data = (test_data_4 > test_data_3) ? test_data_4 : test_data_3;

    // 插入
    test_blocklist.Insert(test_data_4);
    test_blocklist.Insert(test_data_3);
    test_blocklist.Insert(test_data_2);
    test_blocklist.Insert(test_data_1);
    test_blocklist.Erase(test_data_2);

    // 检查具体数据
    ASSERT_EQ(1, database::BlockListTestPeer::metadata_count(test_blocklist));
    ASSERT_EQ(1, database::BlockListTestPeer::block_count(test_blocklist));

    ASSERT_EQ(sizeof(test_metadata1),
              database::BlockListTestPeer::metadata_entry_size(test_blocklist));

    const auto& metadata_vector = database::BlockListTestPeer::metadata(test_blocklist);

    EXPECT_EQ(3, metadata_vector[0].size);

    EXPECT_STREQ("d", metadata_vector[0].max_data.key);
    EXPECT_EQ(4, metadata_vector[0].max_data.value);
    EXPECT_EQ(0, metadata_vector[0].offset);

    EXPECT_STREQ(test_data_4.key,
                 database::BlockListTestPeer::block_max_data(test_blocklist, 0).key);
    EXPECT_EQ(test_data_4.value,
              database::BlockListTestPeer::block_max_data(test_blocklist, 0).value);

    // 检查合并后 data 文件中元素的实际排列
    test_blocklist.flush();

    std::ifstream data_file(data_path_, std::ios::binary);
    ASSERT_TRUE(data_file.is_open());

    // 定位到合并后的 block
    data_file.seekg(metadata_vector[0].offset);
    ASSERT_TRUE(data_file.good());

    // 读取三个有效元素
    std::array<Data<char[61], int>, 3> actual_data{};

    data_file.read(reinterpret_cast<char*>(actual_data.data()), sizeof(actual_data));
    ASSERT_TRUE(data_file.good());

    EXPECT_STREQ(test_data_1.key, actual_data[0].key);
    EXPECT_EQ(test_data_1.value, actual_data[0].value);

    EXPECT_STREQ(test_data_3.key, actual_data[1].key);
    EXPECT_EQ(test_data_3.value, actual_data[1].value);

    EXPECT_STREQ(test_data_4.key, actual_data[2].key);
    EXPECT_EQ(test_data_4.value, actual_data[2].value);
}

TEST_F(BlockListTest, DISABLED_Modify) {
    // TODO: Verify Modify() behavior for both existing and non-existing entries.
}

TEST_F(BlockListTest, DISABLED_Persistence) {
    // TODO: Destroy/flush a BlockList instance, reopen with the same file paths, and verify data.
}
