#include <filesystem>
#include <format>
#include <fstream>
#include <set>
#include <stdexcept>
#include <string>

#include <gtest/gtest.h>

#include "FileUtil.hpp"
#include "ProcessUtil.hpp"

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

        std::set<std::string> names() const {
            std::set<std::string> result;
            for(const auto& entry: std::filesystem::directory_iterator(base))
                result.insert(entry.path().filename().string());

            return result;
        }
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

TEST_F(ReplaceFileContentsTest, AnExistingTmpNeighbourSurvivesASuccess) {
    const auto target = base / "target.txt";
    const auto neighbour = base / "target.txt.tmp";
    std::ofstream(target, std::ios::binary) << "old";
    std::ofstream(neighbour, std::ios::binary) << "someone else's file";
    const std::set<std::string> expected{"target.txt", "target.txt.tmp"};

    replaceFileContents(target, "new");

    EXPECT_EQ(readFileAsString(target), "new");
    EXPECT_EQ(readFileAsString(neighbour), "someone else's file");
    EXPECT_EQ(names(), expected);
}

TEST_F(ReplaceFileContentsTest, AnExistingTmpNeighbourSurvivesARefusal) {
    const auto target = base / "target.txt";
    const auto neighbour = base / "target.txt.tmp";
    std::ofstream(target, std::ios::binary) << "new";
    std::ofstream(neighbour, std::ios::binary) << "someone else's file";
    const std::set<std::string> expected{"target.txt", "target.txt.tmp"};

    std::filesystem::permissions(
        target,
        std::filesystem::perms::owner_read,
        std::filesystem::perm_options::replace
    );
    EXPECT_THROW(replaceFileContents(target, "newer"), std::runtime_error);
    EXPECT_EQ(readFileAsString(target), "new");
    EXPECT_EQ(readFileAsString(neighbour), "someone else's file");
    EXPECT_EQ(names(), expected);
}

TEST_F(ReplaceFileContentsTest, NoStrayNeighbourStaysAfterSuccessOrFailure) {
    const auto target = base / "target.txt";
    std::filesystem::create_directories(base / "folder");

    replaceFileContents(target, "first");
    replaceFileContents(target, "second");
    EXPECT_THROW(
        replaceFileContents(base / "folder", "new"),
        std::runtime_error
    );

    const std::set<std::string> expected{"folder", "target.txt"};
    EXPECT_EQ(names(), expected);
    EXPECT_EQ(readFileAsString(target), "second");
}

TEST_F(ReplaceFileContentsTest, ATakenTemporaryNameIsSkippedNotOverwritten) {
    const auto processId = currentProcessId();
    const auto target = base / "target.txt";
    std::ofstream(target, std::ios::binary) << "old";
    std::set<std::string> expected{"target.txt"};
    std::string contents = "old";

    auto attempt = [&] {
        try {
            replaceFileContents(target, "new");
            contents = "new";
            return true;
        }
        catch(const std::runtime_error&) {
            EXPECT_EQ(readFileAsString(target), contents);
            return false;
        }
    };

    // The temporary counter is process-wide, so take ever later names until
    // a call runs into them.
    constexpr int Window = 256;
    constexpr int MaxRounds = 64;
    int taken = 0;
    int refused = 0;
    for(int round = 0; round < MaxRounds && refused == 0; ++round) {
        for(; taken < (round + 1) * Window; ++taken) {
            const auto name =
                std::format("target.txt.{}.{}.tmp", processId, taken);
            std::ofstream(base / name, std::ios::binary)
                << "someone else's file";
            expected.insert(name);
        }
        if(!attempt())
            ++refused;
    }
    ASSERT_GT(refused, 0);

    bool replaced = false;
    for(int call = 0; call < Window && !replaced; ++call)
        replaced = attempt();

    EXPECT_TRUE(replaced);
    EXPECT_EQ(readFileAsString(target), "new");
    EXPECT_EQ(names(), expected);
    for(const auto& name: expected) {
        if(name != "target.txt")
            EXPECT_EQ(readFileAsString(base / name), "someone else's file");
    }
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

TEST(FileUtil, RecognizesAnLfsPointer) {
    const auto directory = std::filesystem::temp_directory_path();
    const auto pointer = directory / "FileUtilTest_pointer.png";
    const auto real = directory / "FileUtilTest_real.png";
    const auto tiny = directory / "FileUtilTest_tiny.png";
    {
        std::ofstream(pointer, std::ios::binary)
            << "version https://git-lfs.github.com/spec/v1\noid "
               "sha256:00\nsize 268\n";
        std::ofstream(real, std::ios::binary)
            << "\x89PNG\r\n\x1a\n and more bytes than the signature";
        std::ofstream(tiny, std::ios::binary) << "ver";
    }

    EXPECT_TRUE(isLfsPointer(pointer));
    EXPECT_FALSE(isLfsPointer(real));
    EXPECT_FALSE(isLfsPointer(tiny));
    EXPECT_FALSE(isLfsPointer(directory / "FileUtilTest_missing.png"));

    std::filesystem::remove(pointer);
    std::filesystem::remove(real);
    std::filesystem::remove(tiny);
}
