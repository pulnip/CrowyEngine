#include "SessionRequests.hpp"

#include <format>
#include <utility>

#include "Log.hpp"
#include "PathUtil.hpp"

namespace Crowy
{
    Str unsavedEdits(const SceneDocument& document) {
        return std::format(
            "{} has unsaved edits: save_scene or save_scene_as keeps them, "
            "discard drops them",
            toUTF8String(document.Path())
        );
    }

    void SessionRequests::Push(SessionRequest request, RequestDone done) {
        queue.push_back(Pending{std::move(request), std::move(done)});
    }

    void SessionRequests::RunNext() {
        if(queue.empty())
            return;

        const OpenScene* open = std::get_if<OpenScene>(&queue.front().request);
        const bool refused =
            open != nullptr && !open->dropEdits && document.Dirty();
        if(!refused && !bindings.FreesLanded())
            return;

        auto pending = std::move(queue.front());
        queue.pop_front();
        open = std::get_if<OpenScene>(&pending.request);

        Str error;
        if(refused) {
            error = unsavedEdits(document);
        }
        else {
            const auto file = open != nullptr ? open->path : document.Path();
            auto loaded =
                open != nullptr ? document.Load(file) : document.LoadSaved();
            if(loaded) {
                bindings.Unbind();
                auto old = document.Adopt(std::move(*loaded), file);
                bindings.Bind(document.Session());
                old.reset();
            }
            else {
                error = std::format(
                    "cannot load {}: {}",
                    toUTF8String(file),
                    loaded.error()
                );
                LOG_ERROR("Editor", "{}", error);
            }
        }

        if(pending.done)
            pending.done(error);
    }
}
