#include "FileUtil.hpp"

#include <algorithm>
#include <atomic>
#include <format>
#include <fstream>
#include <stdexcept>
#include <system_error>

#include "PathUtil.hpp"
#include "ProcessUtil.hpp"

namespace Crowy
{
    namespace
    {
        template<typename Buffer>
        Buffer readWhole(const std::filesystem::path& path) {
            std::ifstream file(path, std::ios::binary | std::ios::ate);
            if(!file.is_open()) {
                throw std::runtime_error(
                    std::format("Failed to open file: {}", path)
                );
            }

            const auto size = file.tellg();
            file.seekg(0);

            Buffer buffer(static_cast<usize>(size), {});
            file.read(reinterpret_cast<char*>(buffer.data()), size);

            return buffer;
        }
    }

    Str readFileAsString(const std::filesystem::path& path) {
        return readWhole<Str>(path);
    }

    std::vector<u8> readFileAsBinary(const std::filesystem::path& path) {
        return readWhole<std::vector<u8>>(path);
    }

    bool isLfsPointer(const std::filesystem::path& file) {
        constexpr StrView Signature = "version https://git-lfs";

        std::ifstream stream(file, std::ios::binary);
        Str head(Signature.size(), '\0');
        stream.read(head.data(), static_cast<std::streamsize>(head.size()));

        return stream.gcount() ==
                   static_cast<std::streamsize>(Signature.size()) &&
               head == Signature;
    }

    std::vector<DirectoryEntry> listDirectory(
        const std::filesystem::path& directory
    ) {
        std::vector<DirectoryEntry> entries;
        std::error_code error;
        std::filesystem::directory_iterator it(directory, error);
        for(; !error && it != std::filesystem::directory_iterator{};
            it.increment(error)) {
            std::error_code statusError;
            entries.push_back(
                DirectoryEntry{
                    .name = toUTF8String(it->path().filename()),
                    .path = it->path(),
                    .isDirectory = it->is_directory(statusError)
                }
            );
        }
        std::ranges::sort(entries, {}, &DirectoryEntry::name);

        return entries;
    }

    void replaceFileContents(
        const std::filesystem::path& path,
        StrView contents
    ) {
        std::filesystem::path temporary;
        bool created = false;

        const auto fail = [&](StrView reason) {
            if(created) {
                std::error_code ignored;
                std::filesystem::remove(temporary, ignored);
            }
            throw std::runtime_error(
                std::format("cannot write {}: {}", path, reason)
            );
        };

        // POSIX renames over a read-only file, Windows refuses
        std::error_code error;
        const auto target = std::filesystem::status(path, error);
        using std::filesystem::perms;
        if(std::filesystem::exists(target) &&
           (target.permissions() & perms::owner_write) == perms::none)
            fail("the target is read-only");

        std::ofstream file;
        static std::atomic<u32> nextTemporary{0};
        const auto processId = currentProcessId();
        constexpr int Attempts = 16;
        for(int attempt = 0; attempt < Attempts && !created; ++attempt) {
            temporary = path;
            temporary += std::format(
                ".{}.{}.tmp",
                processId,
                nextTemporary.fetch_add(1, std::memory_order_relaxed)
            );
            file.open(
                temporary,
                std::ios::binary | std::ios::out | std::ios::noreplace
            );
            created = file.is_open();
            // a failure with nothing there is not a name collision
            if(!created && !std::filesystem::exists(temporary, error))
                break;
        }
        if(!created)
            fail("cannot create the temporary file");

        file.write(
            contents.data(),
            static_cast<std::streamsize>(contents.size())
        );
        file.close();
        if(!file)
            fail("the stream failed");

        std::filesystem::rename(temporary, path, error);
        if(error)
            fail(error.message());
    }
}
