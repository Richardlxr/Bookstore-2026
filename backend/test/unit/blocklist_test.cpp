#include "database/blocklist.h"
#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <ios>
#include <map>
#include <string>
#include <utility>
#include <vector>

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
    template <class KEY, class VALUE, std::size_t CAPACITY>
    static std::size_t block_count(const BlockList<KEY, VALUE, CAPACITY>& list) {
        return list.block_count_;
    }

    template <class KEY, class VALUE, std::size_t CAPACITY>
    static std::size_t metadata_count(const BlockList<KEY, VALUE, CAPACITY>& list) {
        return list.metadata_.size();
    }

    template <class KEY, class VALUE, std::size_t CAPACITY>
    static std::size_t metadata_entry_size(const BlockList<KEY, VALUE, CAPACITY>& list) {
        return list.METADATA_SIZE;
    }

    template <class KEY, class VALUE, std::size_t CAPACITY>
    static const auto& metadata(const BlockList<KEY, VALUE, CAPACITY>& list) {
        return list.metadata_;
    }

    template <class KEY, class VALUE, std::size_t CAPACITY>
    static std::streamoff block_offset(const BlockList<KEY, VALUE, CAPACITY>& list,
                                       std::size_t index) {
        return list.metadata_.at(index).offset;
    }

    template <class KEY, class VALUE, std::size_t CAPACITY>
    static std::size_t block_size(const BlockList<KEY, VALUE, CAPACITY>& list, std::size_t index) {
        return list.metadata_.at(index).size;
    }

    template <class KEY, class VALUE, std::size_t CAPACITY>
    static const Data<KEY, VALUE>& block_max_data(const BlockList<KEY, VALUE, CAPACITY>& list,
                                                  std::size_t index) {
        return list.metadata_.at(index).max_data;
    }

    template <class KEY, class VALUE, std::size_t CAPACITY>
    static bool dirty_metadata(const BlockList<KEY, VALUE, CAPACITY>& list) {
        return list.dirty_metadata_;
    }

    template <class KEY, class VALUE, std::size_t CAPACITY>
    static const std::string& metadata_path(const BlockList<KEY, VALUE, CAPACITY>& list) {
        return list.metadata_path_;
    }

    template <class KEY, class VALUE, std::size_t CAPACITY>
    static const std::string& data_path(const BlockList<KEY, VALUE, CAPACITY>& list) {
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
    test_blocklist.insert(test_data_2);
    test_blocklist.insert(test_data_1);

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
    ASSERT_TRUE(test_blocklist.exist(test_data_2));
    ASSERT_TRUE(test_blocklist.exist(test_data_1));
}

TEST_F(BlockListTest, FindMultiValue) {
    database::BlockList<char[61], int, 4> test_blocklist(metadata_path_, data_path_);

    ASSERT_EQ(0, database::BlockListTestPeer::block_count(test_blocklist));
    ASSERT_EQ(0, database::BlockListTestPeer::metadata_count(test_blocklist));

    // 准备测试数据
    Data<char[61], int> test_data_1{};
    Data<char[61], int> test_data_2{};
    Data<char[61], int> test_data_3{};
    Data<char[61], int> test_data_4{};

    std::strcpy(test_data_1.key, "a");
    std::strcpy(test_data_2.key, "b");
    std::strcpy(test_data_3.key, "b");
    std::strcpy(test_data_4.key, "d");

    test_data_1.value = 1;
    test_data_2.value = 2;
    test_data_3.value = 3;
    test_data_4.value = 4;

    // 检查空 BlockList
    EXPECT_TRUE(test_blocklist.find(test_data_2.key).empty());

    // 插入三个元素，检查单个 block 内的多值查询
    test_blocklist.insert(test_data_3);
    test_blocklist.insert(test_data_2);
    test_blocklist.insert(test_data_1);

    ASSERT_EQ(1, database::BlockListTestPeer::block_count(test_blocklist));

    auto result = test_blocklist.find(test_data_2.key);
    ASSERT_EQ(2, result.size());
    EXPECT_EQ(2, result[0]);
    EXPECT_EQ(3, result[1]);

    // 插入第四个元素，使相同 key 的元素分布在两个 block 中
    test_blocklist.insert(test_data_4);

    ASSERT_EQ(2, database::BlockListTestPeer::block_count(test_blocklist));
    ASSERT_EQ(2, database::BlockListTestPeer::metadata_count(test_blocklist));

    EXPECT_EQ(2, database::BlockListTestPeer::block_size(test_blocklist, 0));
    EXPECT_EQ(2, database::BlockListTestPeer::block_size(test_blocklist, 1));

    EXPECT_STREQ("b", database::BlockListTestPeer::block_max_data(test_blocklist, 0).key);
    EXPECT_EQ(2, database::BlockListTestPeer::block_max_data(test_blocklist, 0).value);
    EXPECT_STREQ("d", database::BlockListTestPeer::block_max_data(test_blocklist, 1).key);
    EXPECT_EQ(4, database::BlockListTestPeer::block_max_data(test_blocklist, 1).value);

    // 检查跨 block 的多值查询
    result = test_blocklist.find(test_data_2.key);
    ASSERT_EQ(2, result.size());
    EXPECT_EQ(2, result[0]);
    EXPECT_EQ(3, result[1]);

    // 检查首尾元素
    result = test_blocklist.find(test_data_1.key);
    ASSERT_EQ(1, result.size());
    EXPECT_EQ(1, result[0]);

    result = test_blocklist.find(test_data_4.key);
    ASSERT_EQ(1, result.size());
    EXPECT_EQ(4, result[0]);

    // 检查不存在的 key：小于最小值、位于中间、大于最大值
    char missing_key_1[61] = "0";
    char missing_key_2[61] = "c";
    char missing_key_3[61] = "z";

    EXPECT_TRUE(test_blocklist.find(missing_key_1).empty());
    EXPECT_TRUE(test_blocklist.find(missing_key_2).empty());
    EXPECT_TRUE(test_blocklist.find(missing_key_3).empty());
}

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
    test_blocklist.insert(test_data_4);
    test_blocklist.insert(test_data_3);
    test_blocklist.insert(test_data_2);
    test_blocklist.insert(test_data_1);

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
    test_blocklist.insert(test_data_4);
    test_blocklist.insert(test_data_3);
    test_blocklist.insert(test_data_2);
    test_blocklist.insert(test_data_1);
    test_blocklist.erase(test_data_2);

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

TEST_F(BlockListTest, Modify) {
    database::BlockList<char[61], int> test_blocklist(metadata_path_, data_path_);

    // 准备测试数据
    Data<char[61], int> test_data_1{};
    Data<char[61], int> test_data_2{};
    Data<char[61], int> test_data_3{};
    Data<char[61], int> new_test_data_1{};
    Data<char[61], int> new_test_data_2{};
    Data<char[61], int> new_test_data_3{};

    std::strcpy(test_data_1.key, "a");
    std::strcpy(test_data_2.key, "b");
    std::strcpy(test_data_3.key, "d");
    std::strcpy(new_test_data_1.key, "b");
    std::strcpy(new_test_data_2.key, "a");
    std::strcpy(new_test_data_3.key, "c");

    test_data_1.value = 1;
    test_data_2.value = 2;
    test_data_3.value = 3;
    new_test_data_1.value = 4;
    new_test_data_2.value = 0;
    new_test_data_3.value = 5;

    // 插入
    test_blocklist.insert(test_data_3);
    test_blocklist.insert(test_data_2);
    test_blocklist.insert(test_data_1);

    // 只修改 value
    test_blocklist.modify(test_data_2, new_test_data_1);

    EXPECT_FALSE(test_blocklist.exist(test_data_2));
    EXPECT_TRUE(test_blocklist.exist(new_test_data_1));

    auto result = test_blocklist.find(test_data_2.key);
    ASSERT_EQ(1, result.size());
    EXPECT_EQ(4, result[0]);

    // 同时修改 key 和 value，将原本最大的元素移动到最前面
    test_blocklist.modify(test_data_3, new_test_data_2);

    EXPECT_FALSE(test_blocklist.exist(test_data_3));
    EXPECT_TRUE(test_blocklist.exist(new_test_data_2));
    EXPECT_TRUE(test_blocklist.exist(test_data_1));

    // 修改不存在的元素，不应该插入新的数据
    test_blocklist.modify(test_data_3, new_test_data_3);

    EXPECT_FALSE(test_blocklist.exist(test_data_3));
    EXPECT_FALSE(test_blocklist.exist(new_test_data_3));

    // 检查 metadata
    ASSERT_EQ(1, database::BlockListTestPeer::block_count(test_blocklist));
    ASSERT_EQ(1, database::BlockListTestPeer::metadata_count(test_blocklist));

    const auto& metadata_vector = database::BlockListTestPeer::metadata(test_blocklist);

    ASSERT_EQ(1, metadata_vector.size());
    EXPECT_EQ(3, metadata_vector[0].size);
    EXPECT_EQ(0, metadata_vector[0].offset);
    EXPECT_STREQ(new_test_data_1.key, metadata_vector[0].max_data.key);
    EXPECT_EQ(new_test_data_1.value, metadata_vector[0].max_data.value);

    // 检查修改后 data 文件中元素的实际排列
    test_blocklist.flush();

    std::ifstream data_file(data_path_, std::ios::binary);
    ASSERT_TRUE(data_file.is_open());

    data_file.seekg(metadata_vector[0].offset);
    ASSERT_TRUE(data_file.good());

    std::array<Data<char[61], int>, 3> actual_data{};

    data_file.read(reinterpret_cast<char*>(actual_data.data()), sizeof(actual_data));
    ASSERT_TRUE(data_file.good());

    EXPECT_STREQ(new_test_data_2.key, actual_data[0].key);
    EXPECT_EQ(new_test_data_2.value, actual_data[0].value);

    EXPECT_STREQ(test_data_1.key, actual_data[1].key);
    EXPECT_EQ(test_data_1.value, actual_data[1].value);

    EXPECT_STREQ(new_test_data_1.key, actual_data[2].key);
    EXPECT_EQ(new_test_data_1.value, actual_data[2].value);
}

TEST_F(BlockListTest, Persistence) {
    // 准备测试数据
    Data<char[61], int> test_data_1{};
    Data<char[61], int> test_data_2{};
    Data<char[61], int> test_data_3{};
    Data<char[61], int> test_data_4{};

    std::strcpy(test_data_1.key, "a");
    std::strcpy(test_data_2.key, "b");
    std::strcpy(test_data_3.key, "b");
    std::strcpy(test_data_4.key, "d");

    test_data_1.value = 1;
    test_data_2.value = 2;
    test_data_3.value = 3;
    test_data_4.value = 4;

    // 第一次构造 BlockList，插入数据并触发 Split
    {
        database::BlockList<char[61], int, 4> test_blocklist(metadata_path_, data_path_);

        ASSERT_EQ(0, database::BlockListTestPeer::block_count(test_blocklist));
        ASSERT_EQ(0, database::BlockListTestPeer::metadata_count(test_blocklist));

        test_blocklist.insert(test_data_4);
        test_blocklist.insert(test_data_3);
        test_blocklist.insert(test_data_2);
        test_blocklist.insert(test_data_1);

        ASSERT_EQ(2, database::BlockListTestPeer::block_count(test_blocklist));

        test_blocklist.flush();
    }

    // 第二次构造 BlockList，检查文件中恢复的 metadata 和 data
    {
        database::BlockList<char[61], int, 4> test_blocklist(metadata_path_, data_path_);

        ASSERT_EQ(2, database::BlockListTestPeer::block_count(test_blocklist));
        ASSERT_EQ(2, database::BlockListTestPeer::metadata_count(test_blocklist));

        const auto& metadata_vector = database::BlockListTestPeer::metadata(test_blocklist);
        ASSERT_EQ(2, metadata_vector.size());

        EXPECT_EQ(2, metadata_vector[0].size);
        EXPECT_EQ(2, metadata_vector[1].size);

        EXPECT_EQ(0, metadata_vector[0].offset);
        EXPECT_EQ(sizeof(std::array<Data<char[61], int>, 4>), metadata_vector[1].offset);

        EXPECT_STREQ(test_data_2.key, metadata_vector[0].max_data.key);
        EXPECT_EQ(test_data_2.value, metadata_vector[0].max_data.value);
        EXPECT_STREQ(test_data_4.key, metadata_vector[1].max_data.key);
        EXPECT_EQ(test_data_4.value, metadata_vector[1].max_data.value);

        EXPECT_TRUE(test_blocklist.exist(test_data_1));
        EXPECT_TRUE(test_blocklist.exist(test_data_2));
        EXPECT_TRUE(test_blocklist.exist(test_data_3));
        EXPECT_TRUE(test_blocklist.exist(test_data_4));

        auto result = test_blocklist.find(test_data_2.key);
        ASSERT_EQ(2, result.size());
        EXPECT_EQ(2, result[0]);
        EXPECT_EQ(3, result[1]);

        // 删除一个元素并触发 Merge
        test_blocklist.erase(test_data_2);

        ASSERT_EQ(1, database::BlockListTestPeer::block_count(test_blocklist));
        test_blocklist.flush();
    }

    // 第三次构造 BlockList，检查删除及合并后的结果是否正确保存
    {
        database::BlockList<char[61], int, 4> test_blocklist(metadata_path_, data_path_);

        ASSERT_EQ(1, database::BlockListTestPeer::block_count(test_blocklist));
        ASSERT_EQ(1, database::BlockListTestPeer::metadata_count(test_blocklist));

        const auto& metadata_vector = database::BlockListTestPeer::metadata(test_blocklist);
        ASSERT_EQ(1, metadata_vector.size());

        EXPECT_EQ(3, metadata_vector[0].size);
        EXPECT_EQ(0, metadata_vector[0].offset);
        EXPECT_STREQ(test_data_4.key, metadata_vector[0].max_data.key);
        EXPECT_EQ(test_data_4.value, metadata_vector[0].max_data.value);

        EXPECT_TRUE(test_blocklist.exist(test_data_1));
        EXPECT_FALSE(test_blocklist.exist(test_data_2));
        EXPECT_TRUE(test_blocklist.exist(test_data_3));
        EXPECT_TRUE(test_blocklist.exist(test_data_4));

        auto result = test_blocklist.find(test_data_2.key);
        ASSERT_EQ(1, result.size());
        EXPECT_EQ(3, result[0]);
    }
}

TEST_F(BlockListTest, SIZE) {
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

    // 插入,删除并且测试size数据
    test_blocklist.insert(test_data_4);
    ASSERT_EQ(1, test_blocklist.size());
    test_blocklist.insert(test_data_3);
    ASSERT_EQ(2, test_blocklist.size());
    test_blocklist.insert(test_data_2);
    ASSERT_EQ(3, test_blocklist.size());
    test_blocklist.insert(test_data_1);
    ASSERT_EQ(4, test_blocklist.size());

    test_blocklist.erase(test_data_4);
    ASSERT_EQ(3, test_blocklist.size());
    test_blocklist.erase(test_data_3);
    ASSERT_EQ(2, test_blocklist.size());
    test_blocklist.erase(test_data_2);
    ASSERT_EQ(1, test_blocklist.size());
    test_blocklist.erase(test_data_1);
    ASSERT_EQ(0, test_blocklist.size());
}

TEST_F(BlockListTest, Iterator) {
    database::BlockList<char[61], int, 4> test_blocklist(metadata_path_, data_path_);

    // 检查空 BlockList
    EXPECT_TRUE(test_blocklist.begin() == test_blocklist.end());
    EXPECT_FALSE(test_blocklist.begin() != test_blocklist.end());

    // 准备测试数据
    Data<char[61], int> test_data_1{};
    Data<char[61], int> test_data_2{};
    Data<char[61], int> test_data_3{};
    Data<char[61], int> test_data_4{};

    std::strcpy(test_data_1.key, "a");
    std::strcpy(test_data_2.key, "b");
    std::strcpy(test_data_3.key, "b");
    std::strcpy(test_data_4.key, "d");

    test_data_1.value = 1;
    test_data_2.value = 2;
    test_data_3.value = 3;
    test_data_4.value = 4;

    // 检查单元素遍历
    test_blocklist.insert(test_data_4);

    {
        auto it = test_blocklist.begin();

        ASSERT_NE(it, test_blocklist.end());

        EXPECT_STREQ("d", it->key);
        EXPECT_EQ(4, it->value);

        ++it;
        EXPECT_EQ(it, test_blocklist.end());
    }

    // 逆序插入剩余元素，触发 Split
    test_blocklist.insert(test_data_3);
    test_blocklist.insert(test_data_2);
    test_blocklist.insert(test_data_1);

    ASSERT_EQ(2, database::BlockListTestPeer::block_count(test_blocklist));
    ASSERT_EQ(2, database::BlockListTestPeer::block_size(test_blocklist, 0));
    ASSERT_EQ(2, database::BlockListTestPeer::block_size(test_blocklist, 1));

    // 获取迭代器
    auto it = test_blocklist.begin();
    const auto end = test_blocklist.end();

    // 检查比较运算符
    EXPECT_EQ(it, test_blocklist.begin());
    ASSERT_NE(it, end);

    // 检查 operator*
    EXPECT_STREQ("a", (*it).key);
    EXPECT_EQ(1, (*it).value);

    // 检查 operator->
    EXPECT_STREQ("a", it->key);
    EXPECT_EQ(1, it->value);

    // 检查前置自增
    ++it;

    ASSERT_NE(it, end);
    EXPECT_STREQ("b", it->key);
    EXPECT_EQ(2, it->value);

    // 检查后置自增，同时触发跨块读取
    auto old_it = it++;

    ASSERT_NE(it, end);

    EXPECT_STREQ("b", old_it->key);
    EXPECT_EQ(2, old_it->value);

    EXPECT_STREQ("b", it->key);
    EXPECT_EQ(3, it->value);

    // 检查最后一个元素
    ++it;

    ASSERT_NE(it, end);
    EXPECT_STREQ("d", it->key);
    EXPECT_EQ(4, it->value);

    // 最后一个元素自增，正常到达 end
    ++it;

    EXPECT_EQ(it, end);
    EXPECT_FALSE(it != end);

    // 检查非法迭代器操作
    EXPECT_THROW(++it, bookstore::BookStoreError);
    EXPECT_THROW(it++, bookstore::BookStoreError);
    EXPECT_THROW(*it, bookstore::BookStoreError);
    EXPECT_THROW(it.operator->(), bookstore::BookStoreError);

    // 检查范围 for 遍历
    const std::array<Data<char[61], int>, 4> expected_data{
        test_data_1, test_data_2, test_data_3, test_data_4};

    std::size_t index = 0;

    for (const auto& data : test_blocklist) {
        ASSERT_LT(index, expected_data.size());

        EXPECT_STREQ(expected_data[index].key, data.key);
        EXPECT_EQ(expected_data[index].value, data.value);

        ++index;
    }

    EXPECT_EQ(expected_data.size(), index);

    // 检查不同迭代器之间的独立性
    auto it1 = test_blocklist.begin();
    auto it2 = test_blocklist.begin();

    EXPECT_EQ(it1, it2);

    ++it1;
    ++it1;

    EXPECT_NE(it1, it2);
    EXPECT_EQ(3, it1->value);
    EXPECT_EQ(1, it2->value);
}

TEST_F(BlockListTest, IteratorDecrementEmptyAndNull) {
    using List = database::BlockList<char[61], int, 4>;

    // Default-constructed (null) iterator cannot be decremented
    List::Iterator null_it;
    EXPECT_THROW(--null_it, bookstore::BookStoreError);
    EXPECT_THROW(null_it--, bookstore::BookStoreError);
    EXPECT_EQ(null_it, List::Iterator{});

    // Empty BlockList: begin() == end(), neither can be decremented
    List test_blocklist(metadata_path_, data_path_);
    auto begin_it = test_blocklist.begin();
    auto end_it = test_blocklist.end();

    ASSERT_EQ(begin_it, end_it);

    EXPECT_THROW(--begin_it, bookstore::BookStoreError);
    EXPECT_THROW(begin_it--, bookstore::BookStoreError);
    EXPECT_EQ(begin_it, test_blocklist.end());

    EXPECT_THROW(--end_it, bookstore::BookStoreError);
    EXPECT_THROW(end_it--, bookstore::BookStoreError);
    EXPECT_EQ(end_it, test_blocklist.end());

    // Emptied BlockList after insert and erase must behave identically
    const Data<char[61], int> entry_a("a", 1);
    const Data<char[61], int> entry_b("b", 2);
    test_blocklist.insert(entry_a);
    test_blocklist.insert(entry_b);
    test_blocklist.erase(entry_a);
    test_blocklist.erase(entry_b);

    ASSERT_EQ(0u, test_blocklist.size());
    auto cleared_end = test_blocklist.end();
    ASSERT_EQ(test_blocklist.begin(), cleared_end);
    EXPECT_THROW(--cleared_end, bookstore::BookStoreError);
    EXPECT_THROW(cleared_end--, bookstore::BookStoreError);
    EXPECT_EQ(cleared_end, test_blocklist.end());
}

TEST_F(BlockListTest, IteratorDecrementSingleElement) {
    database::BlockList<char[61], int, 4> test_blocklist(metadata_path_, data_path_);
    test_blocklist.insert(Data<char[61], int>("d", 4));

    // Prefix decrement from end() lands on the sole element
    auto it = test_blocklist.end();
    auto& ref = --it;

    EXPECT_EQ(&ref, &it);
    ASSERT_EQ(it, test_blocklist.begin());
    EXPECT_STREQ("d", (*it).key);
    EXPECT_EQ(4, (*it).value);
    EXPECT_STREQ("d", it->key);
    EXPECT_EQ(4, it->value);

    // Decrementing begin() throws and preserves the valid iterator position
    EXPECT_THROW(--it, bookstore::BookStoreError);
    EXPECT_EQ(it, test_blocklist.begin());
    EXPECT_STREQ("d", it->key);
    EXPECT_EQ(4, it->value);

    EXPECT_THROW(it--, bookstore::BookStoreError);
    EXPECT_EQ(it, test_blocklist.begin());
    EXPECT_STREQ("d", it->key);
    EXPECT_EQ(4, it->value);

    // Postfix decrement from end() returns previous end() copy and moves to begin()
    auto it2 = test_blocklist.end();
    auto old_it = it2--;

    EXPECT_EQ(old_it, test_blocklist.end());
    EXPECT_THROW(*old_it, bookstore::BookStoreError);
    ASSERT_EQ(it2, test_blocklist.begin());
    EXPECT_STREQ("d", it2->key);
    EXPECT_EQ(4, it2->value);

    // Forward to end() then back to begin()
    ++it2;
    EXPECT_EQ(it2, test_blocklist.end());
    --it2;
    ASSERT_EQ(it2, test_blocklist.begin());
    EXPECT_STREQ("d", it2->key);
    EXPECT_EQ(4, it2->value);
}

TEST_F(BlockListTest, IteratorDecrementPrefixAndPostfixAcrossBlocks) {
    database::BlockList<char[61], int, 4> test_blocklist(metadata_path_, data_path_);

    test_blocklist.insert(Data<char[61], int>("d", 4));
    test_blocklist.insert(Data<char[61], int>("b", 3));
    test_blocklist.insert(Data<char[61], int>("b", 2));
    test_blocklist.insert(Data<char[61], int>("a", 1));

    ASSERT_EQ(2, database::BlockListTestPeer::block_count(test_blocklist));
    ASSERT_EQ(2, database::BlockListTestPeer::block_size(test_blocklist, 0));
    ASSERT_EQ(2, database::BlockListTestPeer::block_size(test_blocklist, 1));

    const auto begin = test_blocklist.begin();
    const auto end = test_blocklist.end();

    // Prefix decrement from end() to last element ("d", 4)
    auto it = end;
    auto& ref_last = --it;
    EXPECT_EQ(&ref_last, &it);
    ASSERT_NE(it, end);
    EXPECT_STREQ("d", (*it).key);
    EXPECT_EQ(4, (*it).value);

    // Intra-block postfix decrement: ("d", 4) -> ("b", 3)
    auto old_last = it--;
    ASSERT_NE(old_last, end);
    EXPECT_STREQ("d", old_last->key);
    EXPECT_EQ(4, old_last->value);
    ASSERT_NE(it, end);
    EXPECT_STREQ("b", it->key);
    EXPECT_EQ(3, it->value);

    // Cross-block prefix decrement: ("b", 3) [block 1, idx 0] -> ("b", 2) [block 0, idx 1]
    auto& ref_prev_block = --it;
    EXPECT_EQ(&ref_prev_block, &it);
    ASSERT_NE(it, end);
    EXPECT_STREQ("b", it->key);
    EXPECT_EQ(2, it->value);

    // Intra-block postfix decrement: ("b", 2) -> ("a", 1) [begin]
    auto old_mid = it--;
    EXPECT_STREQ("b", old_mid->key);
    EXPECT_EQ(2, old_mid->value);
    ASSERT_EQ(it, begin);
    EXPECT_STREQ("a", it->key);
    EXPECT_EQ(1, it->value);

    // Decrementing begin() throws and leaves iterator at begin()
    EXPECT_THROW(--it, bookstore::BookStoreError);
    EXPECT_EQ(it, begin);
    EXPECT_STREQ("a", it->key);
    EXPECT_EQ(1, it->value);

    EXPECT_THROW(it--, bookstore::BookStoreError);
    EXPECT_EQ(it, begin);
    EXPECT_STREQ("a", it->key);
    EXPECT_EQ(1, it->value);

    // Cross-block postfix decrement explicitly checks returned snapshot across block reload
    auto cross_it = begin;
    ++cross_it;
    ++cross_it;
    ASSERT_STREQ("b", cross_it->key);
    ASSERT_EQ(3, cross_it->value);

    auto cross_old = cross_it--;
    EXPECT_STREQ("b", cross_old->key);
    EXPECT_EQ(3, cross_old->value);
    EXPECT_STREQ("b", cross_it->key);
    EXPECT_EQ(2, cross_it->value);

    // Postfix decrement directly on multi-block end()
    auto post_end = end;
    auto old_end = post_end--;
    EXPECT_EQ(old_end, end);
    EXPECT_THROW(*old_end, bookstore::BookStoreError);
    ASSERT_NE(post_end, end);
    EXPECT_STREQ("d", post_end->key);
    EXPECT_EQ(4, post_end->value);

    // Chained prefix decrement across two steps: end() -> ("d", 4) -> ("b", 3)
    auto chain_it = end;
    auto& chain_ref = --(--chain_it);
    EXPECT_EQ(&chain_ref, &chain_it);
    EXPECT_STREQ("b", chain_it->key);
    EXPECT_EQ(3, chain_it->value);

    // Independence between two iterators during decrement
    auto it1 = end;
    --it1;
    auto it2 = it1;
    ASSERT_EQ(it1, it2);

    --it1;
    --it1;
    EXPECT_NE(it1, it2);
    EXPECT_STREQ("b", it1->key);
    EXPECT_EQ(2, it1->value);
    EXPECT_STREQ("d", it2->key);
    EXPECT_EQ(4, it2->value);
}

TEST_F(BlockListTest, IteratorDecrementMultiBlockNonContiguousAndPersistence) {
    const std::vector<int> initial_keys{5, 10, 15, 20, 25, 30, 35, 40};

    {
        database::BlockList<int, int, 4> test_blocklist(metadata_path_, data_path_);

        // Insert in an order that splits logical block 0 after block 1 already exists,
        // decoupling logical metadata order from physical file offsets.
        test_blocklist.insert(Data<int, int>(10, 100));
        test_blocklist.insert(Data<int, int>(20, 200));
        test_blocklist.insert(Data<int, int>(30, 300));
        test_blocklist.insert(Data<int, int>(40, 400));
        test_blocklist.insert(Data<int, int>(5, 50));
        test_blocklist.insert(Data<int, int>(15, 150));
        test_blocklist.insert(Data<int, int>(25, 250));
        test_blocklist.insert(Data<int, int>(35, 350));

        ASSERT_GE(database::BlockListTestPeer::block_count(test_blocklist), 3u);

        // Full reverse traversal from end() back to begin()
        std::vector<int> reverse_keys;
        auto it = test_blocklist.end();
        while (it != test_blocklist.begin()) {
            --it;
            reverse_keys.push_back(it->key);
            EXPECT_EQ(it->key * 10, it->value);
        }

        const std::vector<int> expected_reverse(initial_keys.rbegin(), initial_keys.rend());
        EXPECT_EQ(expected_reverse, reverse_keys);

        // Zig-zag ++ and -- across every adjacent step (including every block boundary)
        auto step_it = test_blocklist.begin();
        for (std::size_t i = 0; i + 1 < initial_keys.size(); ++i) {
            ASSERT_EQ(initial_keys[i], step_it->key);

            ++step_it;
            ASSERT_NE(step_it, test_blocklist.end());
            EXPECT_EQ(initial_keys[i + 1], step_it->key);

            --step_it;
            EXPECT_EQ(initial_keys[i], step_it->key);

            ++step_it;
            EXPECT_EQ(initial_keys[i + 1], step_it->key);
        }

        // Step onto end() and step back onto last element
        ++step_it;
        EXPECT_EQ(step_it, test_blocklist.end());
        --step_it;
        EXPECT_EQ(initial_keys.back(), step_it->key);

        // Erase entries to trigger merges, then verify reverse traversal on remaining entries
        test_blocklist.erase(Data<int, int>(15, 150));
        test_blocklist.erase(Data<int, int>(20, 200));
        test_blocklist.erase(Data<int, int>(25, 250));

        const std::vector<int> expected_after_erase{40, 35, 30, 10, 5};
        std::vector<int> actual_after_erase;
        auto merge_it = test_blocklist.end();
        while (merge_it != test_blocklist.begin()) {
            --merge_it;
            actual_after_erase.push_back(merge_it->key);
            EXPECT_EQ(merge_it->key * 10, merge_it->value);
        }
        EXPECT_EQ(expected_after_erase, actual_after_erase);
    }

    // Reopen persisted BlockList and verify reverse traversal and begin() boundary
    {
        database::BlockList<int, int, 4> reopened(metadata_path_, data_path_);

        const std::vector<int> expected_persisted_reverse{40, 35, 30, 10, 5};
        std::vector<int> actual_persisted_reverse;
        auto it = reopened.end();
        while (it != reopened.begin()) {
            --it;
            actual_persisted_reverse.push_back(it->key);
            EXPECT_EQ(it->key * 10, it->value);
        }
        EXPECT_EQ(expected_persisted_reverse, actual_persisted_reverse);
        EXPECT_THROW(--it, bookstore::BookStoreError);
        EXPECT_THROW(it--, bookstore::BookStoreError);
    }
}

TEST_F(BlockListTest, IteratorDecrementSingleEntryBlocks) {
    database::BlockList<int, int, 4> test_blocklist(metadata_path_, data_path_);

    // Build blocks with both a single-entry middle block and a single-entry tail block
    // under CAPACITY = 4 (where 3 + 1 exceeds MERGE_LIMIT = 3, preventing merges).
    for (int key : {10, 20, 30, 40, 50, 60, 5, 70}) {
        test_blocklist.insert(Data<int, int>(key, key * 10));
    }
    test_blocklist.erase(Data<int, int>(30, 300));

    for (int key : {80, 90, 95, 75}) {
        test_blocklist.insert(Data<int, int>(key, key * 10));
    }
    test_blocklist.erase(Data<int, int>(90, 900));

    const std::vector<int> expected_reverse{95, 80, 75, 70, 60, 50, 40, 20, 10, 5};

    // Prefix reverse traversal across size-1 tail and middle blocks
    std::vector<int> prefix_keys;
    auto it = test_blocklist.end();
    while (it != test_blocklist.begin()) {
        --it;
        prefix_keys.push_back(it->key);
        EXPECT_EQ(it->key * 10, it->value);
    }
    EXPECT_EQ(expected_reverse, prefix_keys);

    // Postfix reverse traversal from end() back to begin()
    std::vector<int> postfix_keys;
    auto post_it = test_blocklist.end();
    auto old_end = post_it--;
    EXPECT_EQ(old_end, test_blocklist.end());

    while (true) {
        postfix_keys.push_back(post_it->key);
        EXPECT_EQ(post_it->key * 10, post_it->value);
        if (post_it == test_blocklist.begin()) {
            break;
        }
        const int prev_key = post_it->key;
        auto snapshot = post_it--;
        EXPECT_EQ(prev_key, snapshot->key);
    }
    EXPECT_EQ(expected_reverse, postfix_keys);
}

TEST_F(BlockListTest, SingleEntryInsertFlushReopenAndEraseToEmpty) {
    const Data<int, int> first_entry(10, 100);
    const Data<int, int> second_entry(20, 200);

    // Insert a single entry into an empty BlockList and flush explicitly.
    {
        database::BlockList<int, int, 4> list(metadata_path_, data_path_);
        list.insert(first_entry);

        ASSERT_EQ(1u, list.size());
        EXPECT_TRUE(list.exist(first_entry));
        EXPECT_EQ((std::vector<int>{100}), list.find(10));

        auto it = list.begin();
        ASSERT_NE(it, list.end());
        EXPECT_EQ(10, it->key);
        EXPECT_EQ(100, it->value);
        ++it;
        EXPECT_EQ(it, list.end());

        list.flush();
    }

    // Reopen, verify the single entry persisted, then erase back to empty and rely on destructor.
    {
        database::BlockList<int, int, 4> list(metadata_path_, data_path_);
        ASSERT_EQ(1u, list.size());
        EXPECT_TRUE(list.exist(first_entry));
        EXPECT_EQ((std::vector<int>{100}), list.find(10));

        list.erase(first_entry);
        EXPECT_EQ(0u, list.size());
        EXPECT_FALSE(list.exist(first_entry));
        EXPECT_TRUE(list.find(10).empty());
        EXPECT_EQ(list.begin(), list.end());
    }

    // Reopen empty BlockList, verify empty state, then insert again and rely on destructor.
    {
        database::BlockList<int, int, 4> list(metadata_path_, data_path_);
        EXPECT_EQ(0u, list.size());
        EXPECT_FALSE(list.exist(first_entry));
        EXPECT_TRUE(list.find(10).empty());
        EXPECT_EQ(list.begin(), list.end());

        list.insert(second_entry);
        EXPECT_EQ(1u, list.size());
    }

    // Reopen and verify the newly inserted entry persisted.
    {
        database::BlockList<int, int, 4> list(metadata_path_, data_path_);
        ASSERT_EQ(1u, list.size());
        EXPECT_FALSE(list.exist(first_entry));
        EXPECT_TRUE(list.exist(second_entry));
        EXPECT_EQ((std::vector<int>{200}), list.find(20));
    }
}

TEST_F(BlockListTest, EraseWithoutMergePersistsAcrossReadsAndReopen) {
    {
        database::BlockList<int, int, 8> list(metadata_path_, data_path_);

        for (int key : {10, 20, 30, 40, 50}) {
            list.insert(Data<int, int>(key, key * 10));
        }
        ASSERT_EQ(1u, database::BlockListTestPeer::block_count(list));

        // Erase a middle entry and the max entry without emptying or merging the block.
        list.erase(Data<int, int>(30, 300));
        list.erase(Data<int, int>(50, 500));

        ASSERT_EQ(1u, database::BlockListTestPeer::block_count(list));
        ASSERT_EQ(3u, list.size());
        EXPECT_TRUE(list.exist(Data<int, int>(10, 100)));
        EXPECT_TRUE(list.exist(Data<int, int>(20, 200)));
        EXPECT_FALSE(list.exist(Data<int, int>(30, 300)));
        EXPECT_TRUE(list.exist(Data<int, int>(40, 400)));
        EXPECT_FALSE(list.exist(Data<int, int>(50, 500)));

        std::vector<int> forward_keys;
        for (const auto& entry : list) {
            forward_keys.push_back(entry.key);
        }
        EXPECT_EQ((std::vector<int>{10, 20, 40}), forward_keys);

        list.flush();
    }

    {
        database::BlockList<int, int, 8> reopened(metadata_path_, data_path_);
        ASSERT_EQ(3u, reopened.size());
        EXPECT_TRUE(reopened.exist(Data<int, int>(10, 100)));
        EXPECT_TRUE(reopened.exist(Data<int, int>(20, 200)));
        EXPECT_FALSE(reopened.exist(Data<int, int>(30, 300)));
        EXPECT_TRUE(reopened.exist(Data<int, int>(40, 400)));
        EXPECT_FALSE(reopened.exist(Data<int, int>(50, 500)));

        std::vector<int> forward_keys;
        for (const auto& entry : reopened) {
            forward_keys.push_back(entry.key);
        }
        EXPECT_EQ((std::vector<int>{10, 20, 40}), forward_keys);
    }
}

TEST_F(BlockListTest, FlushPersistsDirtyBlocksBeforeDestruction) {
    database::BlockList<int, int, 4> list(metadata_path_, data_path_);

    for (int key : {30, 10, 50, 20, 60, 40}) {
        list.insert(Data<int, int>(key, key * 10));
    }
    list.modify(Data<int, int>(20, 200), Data<int, int>(20, 202));
    list.erase(Data<int, int>(50, 500));

    // Flush while the original instance is still alive, then copy the backing files
    // into an isolated snapshot to verify disk durability independently of ~BlockList().
    list.flush();

    const fs::path snap_meta = test_dir_ / "snapshot_metadata.bin";
    const fs::path snap_data = test_dir_ / "snapshot_data.bin";
    fs::copy_file(metadata_file_, snap_meta, fs::copy_options::overwrite_existing);
    fs::copy_file(data_file_, snap_data, fs::copy_options::overwrite_existing);

    database::BlockList<int, int, 4> snapshot(snap_meta.string(), snap_data.string());
    ASSERT_EQ(5u, snapshot.size());

    std::vector<std::pair<int, int>> actual;
    for (const auto& entry : snapshot) {
        actual.emplace_back(entry.key, entry.value);
    }
    EXPECT_EQ(
        actual,
        (std::vector<std::pair<int, int>>{{10, 100}, {20, 202}, {30, 300}, {40, 400}, {60, 600}}));
    EXPECT_FALSE(snapshot.exist(Data<int, int>(50, 500)));
}

TEST_F(BlockListTest, CacheEvictionExceedingDefaultCapacity128AndReopen) {
    std::map<int, int> expected;

    {
        database::BlockList<int, int, 4> list(metadata_path_, data_path_);

        // Insert 500 entries in pseudo-random coprime order (gcd(97, 500) == 1) so splits occur
        // across the key space and produce well over 128 blocks, forcing LRU cache evictions.
        for (int i = 0; i < 500; ++i) {
            const int key = (i * 97) % 500;
            const int value = key * 10;
            list.insert(Data<int, int>(key, value));
            expected[key] = value;
        }

        ASSERT_GT(database::BlockListTestPeer::block_count(list), 128u);
        ASSERT_EQ(expected.size(), list.size());

        // Read back every entry (including cold evicted blocks) via exist, find, and iteration.
        for (const auto& [key, value] : expected) {
            ASSERT_TRUE(list.exist(Data<int, int>(key, value))) << "Missing key " << key;
            EXPECT_EQ((std::vector<int>{value}), list.find(key)) << "Wrong find for key " << key;
        }

        // Perform mixed erases, modifies, and inserts across both cold and hot blocks.
        for (int key = 0; key < 500; key += 5) {
            list.erase(Data<int, int>(key, expected.at(key)));
            expected.erase(key);
        }

        for (int key = 1; key < 500; key += 7) {
            auto it = expected.find(key);
            if (it != expected.end()) {
                const int new_value = key * 100 + 7;
                list.modify(Data<int, int>(key, it->second), Data<int, int>(key, new_value));
                it->second = new_value;
            }
        }

        for (int key = 500; key < 560; ++key) {
            const int value = key * 10;
            list.insert(Data<int, int>(key, value));
            expected[key] = value;
        }

        ASSERT_EQ(expected.size(), list.size());

        std::vector<std::pair<int, int>> forward_actual;
        for (const auto& entry : list) {
            forward_actual.emplace_back(entry.key, entry.value);
        }
        const std::vector<std::pair<int, int>> expected_vec(expected.begin(), expected.end());
        EXPECT_EQ(expected_vec, forward_actual);
    }

    // Reopen without an explicit flush() call to verify destructor + eviction persistence.
    {
        database::BlockList<int, int, 4> reopened(metadata_path_, data_path_);
        ASSERT_EQ(expected.size(), reopened.size());

        for (int key = 0; key < 560; ++key) {
            auto it = expected.find(key);
            if (it == expected.end()) {
                EXPECT_TRUE(reopened.find(key).empty()) << "Erased key still present: " << key;
            } else {
                ASSERT_TRUE(reopened.exist(Data<int, int>(key, it->second)))
                    << "Persisted key missing after reopen: " << key;
                EXPECT_EQ((std::vector<int>{it->second}), reopened.find(key));
            }
        }

        std::vector<std::pair<int, int>> reverse_actual;
        auto it = reopened.end();
        while (it != reopened.begin()) {
            --it;
            reverse_actual.emplace_back(it->key, it->value);
        }
        const std::vector<std::pair<int, int>> expected_reverse(expected.rbegin(), expected.rend());
        EXPECT_EQ(expected_reverse, reverse_actual);
    }
}

TEST_F(BlockListTest, ReopenReadOnlyCleanEvictionThenPartialModify) {
    std::map<int, int> expected;

    // Populate > 128 blocks on disk first.
    {
        database::BlockList<int, int, 4> list(metadata_path_, data_path_);
        for (int i = 0; i < 450; ++i) {
            const int key = (i * 73) % 450;
            list.insert(Data<int, int>(key, key * 2));
            expected[key] = key * 2;
        }
        ASSERT_GT(database::BlockListTestPeer::block_count(list), 128u);
    }

    // Reopen, scan all blocks read-only (populates cache with clean blocks and triggers clean
    // evictions), then mutate only a sparse subset of entries.
    {
        database::BlockList<int, int, 4> list(metadata_path_, data_path_);
        ASSERT_EQ(expected.size(), list.size());

        std::size_t scanned = 0;
        for (const auto& entry : list) {
            EXPECT_EQ(expected.at(entry.key), entry.value);
            ++scanned;
        }
        ASSERT_EQ(expected.size(), scanned);

        for (int key : {0, 111, 222, 333, 444}) {
            const int updated = key * 2 + 1;
            list.modify(Data<int, int>(key, expected.at(key)), Data<int, int>(key, updated));
            expected[key] = updated;
        }
        for (int key : {50, 200, 400}) {
            list.erase(Data<int, int>(key, expected.at(key)));
            expected.erase(key);
        }
    }

    // Reopen again and verify both modified and untouched blocks remained intact.
    {
        database::BlockList<int, int, 4> reopened(metadata_path_, data_path_);
        ASSERT_EQ(expected.size(), reopened.size());

        std::vector<std::pair<int, int>> actual;
        for (const auto& entry : reopened) {
            actual.emplace_back(entry.key, entry.value);
        }
        const std::vector<std::pair<int, int>> expected_vec(expected.begin(), expected.end());
        EXPECT_EQ(expected_vec, actual);

        for (int key : {50, 200, 400}) {
            EXPECT_TRUE(reopened.find(key).empty());
        }
    }
}
