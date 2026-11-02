#include "SceneDocument.hpp"

#include <exception>
#include <format>
#include <system_error>
#include <utility>

#include "FileUtil.hpp"
#include "JsonLoader.hpp"
#include "PathUtil.hpp"
#include "Scene.hpp"

namespace Crowy
{
    namespace
    {
        template<typename Load>
        std::expected<LoadedScene, Str> loadInto(
            RAII<WorldSession> session,
            Load&& load
        ) {
            try {
                load(*session);
                auto text = saveSceneText(session->GetWorld());

                return LoadedScene{std::move(session), std::move(text)};
            }
            catch(const std::exception& error) {
                return std::unexpected(Str(error.what()));
            }
        }
    }

    SceneDocument::SceneDocument(SessionMaker makeSession)
        : makeSession(std::move(makeSession)), session(this->makeSession()) {}

    void SceneDocument::Open(const std::filesystem::path& file) {
        session->Load(file);
        path = file;
        rebase();
    }

    std::expected<LoadedScene, Str> SceneDocument::Load(
        const std::filesystem::path& file
    ) const {
        return loadInto(makeSession(), [&](WorldSession& loaded) {
            loaded.Load(file);
        });
    }

    std::expected<LoadedScene, Str> SceneDocument::LoadSaved() const {
        return loadInto(makeSession(), [&](WorldSession& loaded) {
            loaded.Load(parseJsonString(baseline));
        });
    }

    RAII<WorldSession> SceneDocument::Adopt(
        LoadedScene loaded,
        const std::filesystem::path& file
    ) {
        std::swap(session, loaded.session);
        path = file;
        baseline = std::move(loaded.text);
        markClean();

        return std::move(loaded.session);
    }

    std::expected<void, Str> SceneDocument::Save() {
        return write(path);
    }

    bool SceneDocument::WouldOverwrite(
        const std::filesystem::path& file
    ) const {
        std::error_code error;
        if(!std::filesystem::exists(file, error))
            return false;

        return !std::filesystem::equivalent(file, path, error);
    }

    std::expected<void, Str> SceneDocument::SaveAs(
        const std::filesystem::path& file,
        bool overwrite
    ) {
        if(!overwrite && WouldOverwrite(file)) {
            return std::unexpected(
                std::format(
                    "cannot write {}: it exists, pass overwrite to replace it",
                    file
                )
            );
        }

        auto result = write(file);
        if(result)
            path = file;

        return result;
    }

    void SceneDocument::Track() {
        const auto& world = session->GetWorld();
        if(world.Revision() != trackedRevision) {
            trackedRevision = world.Revision();
            dirty = true;
            compareOwed = true;
        }
        else if(compareOwed) {
            compareOwed = false;
            try {
                dirty = saveSceneText(world) != baseline;
            }
            catch(const std::exception&) {
                dirty = true;
            }
        }
    }

    std::expected<void, Str> SceneDocument::write(
        const std::filesystem::path& file
    ) {
        try {
            auto text = saveSceneText(session->GetWorld());
            replaceFileContents(file, text);
            baseline = std::move(text);
        }
        catch(const std::exception& error) {
            return std::unexpected(Str(error.what()));
        }

        markClean();

        return {};
    }

    void SceneDocument::rebase() {
        baseline = saveSceneText(session->GetWorld());
        markClean();
    }

    void SceneDocument::markClean() {
        dirty = false;
        trackedRevision = session->GetWorld().Revision();
        compareOwed = false;
    }
}
