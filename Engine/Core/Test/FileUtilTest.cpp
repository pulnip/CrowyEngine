#include <filesystem>
#include <fstream>
#include <stdexcept>

#include <gtest/gtest.h>

#include "FileUtil.hpp"

using namespace Crowy;

namespace
{
    class ReplaceFileContentsTest: public testing::Test {
    protected:
        std::filesystem::path base;

        void SetUp() override {
            base = std::filesystem::temp_directory_path() /
                   "CrowyReplaceFileContentsTest";
            std::filesystem::remove_all(base);
            std::filesystem::create_directories(base);
        }

        void TearDown() override {
            std::filesystem::permissions(
                base / "target.txt",
                std::filesystem::perms::owner_all,
                std::filesystem::perm_options::add,
                ignored
            );
            std::filesystem::remove_all(base);
        }

        std::error_code ignored;
    };
}

TEST_F(
    ReplaceFileContentsTest,
    TheContentsReplaceTheOldOnesAndNoTemporaryStays
) {
    const auto target = base / "target.txt";
    std::ofstream(target, std::ios::binary) << "old contents, longer";

    replaceFileContents(target, "new\n");

    EXPECT_EQ(readFileAsString(target), "new\n");
    EXPECT_FALSE(std::filesystem::exists(base / "target.txt.tmp"));
}

TEST_F(ReplaceFileContentsTest, AFailureLeavesTheTargetAndNoTemporary) {
    const auto target = base / "target.txt";
    std::ofstream(target, std::ios::binary) << "old";
    std::filesystem::create_directories(base / "folder");

    EXPECT_THROW(
        replaceFileContents(base / "folder", "new"),
        std::runtime_error
    );
    EXPECT_TRUE(std::filesystem::is_directory(base / "folder"));
    EXPECT_FALSE(std::filesystem::exists(base / "folder.tmp"));

    EXPECT_THROW(
        replaceFileContents(base / "missing" / "target.txt", "new"),
        std::runtime_error
    );
    EXPECT_FALSE(std::filesystem::exists(base / "missing"));

    std::filesystem::permissions(
        target,
        std::filesystem::perms::owner_read,
        std::filesystem::perm_options::replace
    );
    EXPECT_THROW(replaceFileContents(target, "new"), std::runtime_error);
    EXPECT_EQ(readFileAsString(target), "old");
    EXPECT_FALSE(std::filesystem::exists(base / "target.txt.tmp"));
}

TEST(ListDirectoryTest, EntriesComeSortedByNameAndAMissingDirectoryIsEmpty) {
    const auto base =
        std::filesystem::temp_directory_path() / "CrowyListDirectoryTest";
    std::filesystem::remove_all(base);
    std::filesystem::create_directories(base / "beta");
    std::ofstream(base / "gamma.json") << "{}";
    std::ofstream(base / "alpha.txt") << "a";

    const auto entries = listDirectory(base);

    ASSERT_EQ(entries.size(), 3u);
    EXPECT_EQ(entries[0].name, "alpha.txt");
    EXPECT_FALSE(entries[0].isDirectory);
    EXPECT_EQ(entries[1].name, "beta");
    EXPECT_TRUE(entries[1].isDirectory);
    EXPECT_EQ(entries[1].path, base / "beta");
    EXPECT_EQ(entries[2].name, "gamma.json");
    EXPECT_TRUE(listDirectory(base / "missing").empty());

    std::filesystem::remove_all(base);
}
