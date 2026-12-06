
#include "database/filemanager.h"
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>

namespace fs = std::filesystem;

/**
 * @brief FileManager 的测试环境
 *
 * 每个测试用例执行前，自动准备一个干净的临时目录；
 * 每个测试用例执行后，自动删除目录及其中的文件。
 */
class FileManagerTest : public ::testing::Test {
protected:
    fs::path test_dir_;
    fs::path test_file_;

    /**
     * @brief 每个测试用例执行之前自动调用
     */
    void SetUp() override {
        // 获取操作系统的临时目录
        test_dir_ = fs::temp_directory_path() / "bookstore_filemanager_test";

        // 清除上一次测试可能留下的数据
        fs::remove_all(test_dir_);

        // 创建干净的测试目录
        fs::create_directories(test_dir_);

        // 设置测试文件路径（此时文件尚未创建）
        test_file_ = test_dir_ / "data.bin";
    }

    /**
     * @brief 每个测试用例执行之后自动调用
     */
    void TearDown() override {
        // 删除测试目录及其中所有文件
        fs::remove_all(test_dir_);
    }
};

/**
 * @brief 测试文件初始化
 */
TEST_F(FileManagerTest, Initialization) {
    ASSERT_FALSE(fs::exists(test_file_));

    database::FileManager file_manager(test_file_);

    ASSERT_TRUE(fs::exists(test_file_));
    EXPECT_TRUE(fs::is_regular_file(test_file_));
    EXPECT_EQ(fs::file_size(test_file_), 0);
}

/**
 * @brief 测试 append 接口
 */
TEST_F(FileManagerTest, Append) {
    {
        database::FileManager file_manager(test_file_);

        // 验证返回的偏移量
        EXPECT_EQ(file_manager.append(100), 0);
        EXPECT_EQ(file_manager.append(1), sizeof(int));

    } // 析构 FileManager，使文件流关闭

    // 验证文件大小
    ASSERT_EQ(fs::file_size(test_file_), 2 * sizeof(int));

    // 独立打开文件，验证实际存储的内容
    std::ifstream f(test_file_, std::ios::binary);
    ASSERT_TRUE(f.is_open());

    int value = -1;

    // 验证第一个数据
    ASSERT_TRUE(f.read(reinterpret_cast<char*>(&value), sizeof(value)));
    EXPECT_EQ(value, 100);

    // 验证第二个数据
    ASSERT_TRUE(f.read(reinterpret_cast<char*>(&value), sizeof(value)));
    EXPECT_EQ(value, 1);
}

/**
 * @brief 测试 read 接口
 */
TEST_F(FileManagerTest, Read) {
    database::FileManager file_manager(test_file_);

    file_manager.append(1);
    file_manager.append('a');
    file_manager.append(4);

    // 验证不同类型的数据能否正确读取
    EXPECT_EQ(file_manager.read<int>(0), 1);

    EXPECT_EQ(file_manager.read<char>(sizeof(int)), 'a');

    EXPECT_EQ(file_manager.read<int>(sizeof(int) + sizeof(char)), 4);

    // 验证能否逆序读取
    EXPECT_EQ(file_manager.read<int>(0), 1);
}

/**
 * @brief 测试 write 接口
 */
TEST_F(FileManagerTest, Write) {
    database::FileManager file_manager(test_file_);

    // 准备初始数据并记录偏移量
    auto offset1 = file_manager.append(10);
    auto offset2 = file_manager.append(20);
    auto offset3 = file_manager.append(30);

    // 覆盖第二个数据
    file_manager.write(offset2, 200);

    // 验证目标数据是否被正确修改
    EXPECT_EQ(file_manager.read<int>(offset2), 200);

    // 验证其他数据是否受到影响
    EXPECT_EQ(file_manager.read<int>(offset1), 10);
    EXPECT_EQ(file_manager.read<int>(offset3), 30);

    // 验证覆盖写入没有改变文件末尾的位置
    EXPECT_EQ(file_manager.append(40), 3 * sizeof(int));
}

/**
 * @brief 测试数据持久化
 */
TEST_F(FileManagerTest, Persistence) {
    {
        database::FileManager file_manager(test_file_);

        file_manager.append(100);
        file_manager.append(200);

    } // 第一个 FileManager 被析构

    {
        // 重新打开同一个文件
        database::FileManager file_manager(test_file_);

        // 验证历史数据没有丢失
        EXPECT_EQ(file_manager.read<int>(0), 100);
        EXPECT_EQ(file_manager.read<int>(sizeof(int)), 200);

        // 验证重新打开后仍然可以追加数据
        EXPECT_EQ(file_manager.append(300), 2 * sizeof(int));

    } // 第二个 FileManager 被析构

    // 再次打开，验证新追加的数据
    {
        database::FileManager file_manager(test_file_);

        EXPECT_EQ(file_manager.read<int>(0), 100);
        EXPECT_EQ(file_manager.read<int>(sizeof(int)), 200);
        EXPECT_EQ(file_manager.read<int>(2 * sizeof(int)), 300);
    }
}

/**
 * @brief 测试异常处理
 */
TEST_F(FileManagerTest, InvalidOffset) {
    database::FileManager file_manager(test_file_);

    file_manager.append(100);

    // 负数偏移量
    EXPECT_ANY_THROW(file_manager.read<int>(-1));

    // 偏移量恰好位于文件末尾
    EXPECT_ANY_THROW(file_manager.read<int>(sizeof(int)));

    // 偏移量远远超出文件范围
    EXPECT_ANY_THROW(file_manager.read<int>(1024));
}