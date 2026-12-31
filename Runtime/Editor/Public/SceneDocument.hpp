#pragma once

#include <expected>
#include <filesystem>
#include <functional>

#include "Primitives.hpp"
#include "WorldSession.hpp"

namespace Crowy
{
    struct LoadedScene {
        RAII<WorldSession> session;
        Str text;
    };

    class SceneDocument {
    public:
        using SessionMaker = std::function<RAII<WorldSession>()>;

    private:
        SessionMaker makeSession;
        RAII<WorldSession> session;
        std::filesystem::path path;
        Str baseline;
        bool dirty = false;
        u64 trackedRevision = 0;
        bool compareOwed = false;

    public:
        // an empty session, which Open loads
        explicit SceneDocument(SessionMaker makeSession);

        // the first load; throws on a structural error
        void Open(const std::filesystem::path& file);

        // loads the file, or what was last saved, into a new session; the
        // document is untouched
        [[nodiscard]] std::expected<LoadedScene, Str> Load(
            const std::filesystem::path& file
        ) const;
        [[nodiscard]] std::expected<LoadedScene, Str> LoadSaved() const;

        // `loaded` becomes current and clean; destroy the returned session
        // after taking down what points at it
        [[nodiscard]] RAII<WorldSession> Adopt(
            LoadedScene loaded,
            const std::filesystem::path& file
        );

        // a failure keeps the path, the baseline and dirty
        std::expected<void, Str> Save();
        // refuses an existing file other than the open one unless `overwrite`
        std::expected<void, Str> SaveAs(
            const std::filesystem::path& file,
            bool overwrite = false
        );
        // whether SaveAs would replace a file other than the open one
        [[nodiscard]] bool WouldOverwrite(
            const std::filesystem::path& file
        ) const;

        // once per frame: the first call after the World settles compares with
        // the baseline
        void Track();

        WorldSession& Session() noexcept { return *session; }
        const WorldSession& Session() const noexcept { return *session; }
        const std::filesystem::path& Path() const noexcept { return path; }
        bool Dirty() const noexcept {
            return dirty || session->GetWorld().Revision() != trackedRevision;
        }

    private:
        std::expected<void, Str> write(const std::filesystem::path& file);
        void rebase();
        void markClean();
    };
}
