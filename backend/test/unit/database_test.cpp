#include "database/database.h"
#include <cstring>
#include <filesystem>
#include <gtest/gtest.h>
#include <string>
#include <vector>

namespace fs = std::filesystem;

/**
 * @brief Test fixture for database::DataBase component smoke tests
 *
 * Prepares an isolated temporary directory and a single logical database path
 * prefix before each test, and removes the directory after each test.
 */
class DataBaseTest : public ::testing::Test {
protected:
    fs::path test_dir_;
    fs::path logic_db_file_;
    std::string logic_db_path_;
    fs::path expected_metadata_file_;
    fs::path expected_data_file_;

    void SetUp() override {
        const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
        std::string test_name = info != nullptr ? info->name() : "default";

        test_dir_ = fs::temp_directory_path() / "bookstore_database_test" / test_name;
        fs::remove_all(test_dir_);
        fs::create_directories(test_dir_);

        logic_db_file_ = test_dir_ / "sample_db";
        logic_db_path_ = logic_db_file_.string();
        expected_metadata_file_ = fs::path(logic_db_path_ + ".metadata");
        expected_data_file_ = fs::path(logic_db_path_ + ".data");
    }

    void TearDown() override { fs::remove_all(test_dir_); }
};

// Tip: Keep DataBaseTest lightweight (smoke / contract tests only).
// Remove the "DISABLED_" prefix once you finish implementing database.tpp.

TEST_F(DataBaseTest, PathDerivationAndSmokeCrud) {
    ASSERT_FALSE(fs::exists(expected_metadata_file_));
    ASSERT_FALSE(fs::exists(expected_data_file_));

    database::DataBase<char[61], int> test_database(logic_db_path_);

    // 检查数据库文件是否正确创建
    ASSERT_TRUE(fs::is_regular_file(expected_metadata_file_));
    ASSERT_TRUE(fs::is_regular_file(expected_data_file_));

    // 准备测试数据
    database::Data<char[61], int> test_data_1{};
    database::Data<char[61], int> test_data_2{};
    database::Data<char[61], int> test_data_3{};
    database::Data<char[61], int> test_data_4{};

    std::strcpy(test_data_1.key, "a");
    std::strcpy(test_data_2.key, "b");
    std::strcpy(test_data_3.key, "b");
    std::strcpy(test_data_4.key, "c");

    test_data_1.value = 1;
    test_data_2.value = 2;
    test_data_3.value = 3;
    test_data_4.value = 4;

    // 检查空数据库
    EXPECT_TRUE(test_database.find("a").empty());

    // 检查 insert
    test_database.insert(test_data_3);
    test_database.insert(test_data_2);
    test_database.insert(test_data_1);

    // 检查 find
    auto result = test_database.find("a");

    ASSERT_EQ(1, result.size());
    EXPECT_EQ(1, result[0]);

    result = test_database.find("b");

    ASSERT_EQ(2, result.size());
    EXPECT_EQ(2, result[0]);
    EXPECT_EQ(3, result[1]);

    EXPECT_TRUE(test_database.find("c").empty());

    // 检查 modify
    test_database.modify(test_data_2, test_data_4);

    result = test_database.find("b");

    ASSERT_EQ(1, result.size());
    EXPECT_EQ(3, result[0]);

    result = test_database.find("c");

    ASSERT_EQ(1, result.size());
    EXPECT_EQ(4, result[0]);

    // 检查 erase
    test_database.erase(test_data_3);

    EXPECT_TRUE(test_database.find("b").empty());

    // 检查其他数据是否受到影响
    result = test_database.find("a");

    ASSERT_EQ(1, result.size());
    EXPECT_EQ(1, result[0]);

    result = test_database.find("c");

    ASSERT_EQ(1, result.size());
    EXPECT_EQ(4, result[0]);

    // 删除剩余数据
    test_database.erase(test_data_1);
    test_database.erase(test_data_4);

    EXPECT_TRUE(test_database.find("a").empty());
    EXPECT_TRUE(test_database.find("b").empty());
    EXPECT_TRUE(test_database.find("c").empty());
}

TEST_F(DataBaseTest, PersistenceAcrossInstances) {
    // 准备测试数据
    database::Data<char[61], int> test_data_1{};
    database::Data<char[61], int> test_data_2{};
    database::Data<char[61], int> test_data_3{};
    database::Data<char[61], int> test_data_4{};

    std::strcpy(test_data_1.key, "a");
    std::strcpy(test_data_2.key, "b");
    std::strcpy(test_data_3.key, "b");
    std::strcpy(test_data_4.key, "c");

    test_data_1.value = 1;
    test_data_2.value = 2;
    test_data_3.value = 3;
    test_data_4.value = 4;

    // 第一次构造数据库，插入并修改数据
    {
        database::DataBase<char[61], int> test_database(logic_db_path_);

        test_database.insert(test_data_1);
        test_database.insert(test_data_2);
        test_database.insert(test_data_3);

        test_database.modify(test_data_2, test_data_4);

        auto result = test_database.find("b");

        ASSERT_EQ(1, result.size());
        EXPECT_EQ(3, result[0]);
    }

    // 检查数据库文件是否仍然存在
    ASSERT_TRUE(fs::is_regular_file(expected_metadata_file_));
    ASSERT_TRUE(fs::is_regular_file(expected_data_file_));

    // 第二次构造数据库，检查数据是否正确恢复
    {
        database::DataBase<char[61], int> test_database(logic_db_path_);

        auto result = test_database.find("a");

        ASSERT_EQ(1, result.size());
        EXPECT_EQ(1, result[0]);

        result = test_database.find("b");

        ASSERT_EQ(1, result.size());
        EXPECT_EQ(3, result[0]);

        result = test_database.find("c");

        ASSERT_EQ(1, result.size());
        EXPECT_EQ(4, result[0]);

        // 删除数据
        test_database.erase(test_data_3);

        EXPECT_TRUE(test_database.find("b").empty());
    }

    // 第三次构造数据库，检查删除操作是否持久化
    {
        database::DataBase<char[61], int> test_database(logic_db_path_);

        EXPECT_TRUE(test_database.find("b").empty());

        auto result = test_database.find("a");

        ASSERT_EQ(1, result.size());
        EXPECT_EQ(1, result[0]);

        result = test_database.find("c");

        ASSERT_EQ(1, result.size());
        EXPECT_EQ(4, result[0]);
    }
}

TEST_F(DataBaseTest, CreateParentDirectories) {
    fs::path logic_db_file = test_dir_ / "storage" / "books" / "sample_db";
    std::string logic_db_path = logic_db_file.string();

    ASSERT_FALSE(fs::exists(logic_db_file.parent_path()));

    database::DataBase<char[61], int> test_database(logic_db_path);

    EXPECT_TRUE(fs::is_directory(logic_db_file.parent_path()));

    EXPECT_TRUE(fs::is_regular_file(logic_db_path + ".metadata"));
    EXPECT_TRUE(fs::is_regular_file(logic_db_path + ".data"));
}

TEST_F(DataBaseTest, IteratorForwardAndBackwardSmoke) {
    database::DataBase<char[61], int, 4> test_database(logic_db_path_);

    auto empty_end = test_database.end();
    EXPECT_THROW(--empty_end, bookstore::BookStoreError);

    test_database.insert(database::Data<char[61], int>("d", 4));
    test_database.insert(database::Data<char[61], int>("b", 3));
    test_database.insert(database::Data<char[61], int>("b", 2));
    test_database.insert(database::Data<char[61], int>("a", 1));

    std::vector<int> forward_values;
    for (auto it = test_database.begin(); it != test_database.end(); ++it) {
        forward_values.push_back(it->value);
    }
    EXPECT_EQ((std::vector<int>{1, 2, 3, 4}), forward_values);

    std::vector<int> backward_values;
    auto it = test_database.end();
    while (it != test_database.begin()) {
        --it;
        backward_values.push_back(it->value);
    }
    EXPECT_EQ((std::vector<int>{4, 3, 2, 1}), backward_values);

    EXPECT_THROW(--it, bookstore::BookStoreError);
    EXPECT_THROW(it--, bookstore::BookStoreError);
}