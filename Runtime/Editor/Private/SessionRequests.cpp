#include "SessionRequests.hpp"

#include <exception>
#include <format>
#include <utility>

#include "Log.hpp"
#include "PathUtil.hpp"
#include "Scene.hpp"

namespace Crowy
{
    namespace
    {
        bool refusesOpen(const SceneDocument& document, const OpenScene& open) {
            return !open.dropEdits && document.Dirty();
        }
    }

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

        if(loads(queue.front().request) && !bindings.FreesLanded())
            return;

        auto pending = std::move(queue.front());
        queue.pop_front();
        const auto* open = std::get_if<OpenScene>(&pending.request);
        const auto refusal = open != nullptr && refusesOpen(document, *open)
                                 ? Refusal::UnsavedEdits
                                 : Refusal::None;
        const auto error = std::visit(
            [this](const auto& request) { return run(request); },
            pending.request
        );

        if(pending.done)
            pending.done(error, refusal);
    }

    bool SessionRequests::loads(const SessionRequest& request) const {
        if(const auto* open = std::get_if<OpenScene>(&request))
            return !refusesOpen(document, *open);
        if(std::holds_alternative<StartPlay>(request))
            return play == nullptr;

        return std::holds_alternative<DiscardEdits>(request);
    }

    Str SessionRequests::run(const OpenScene& open) {
        if(refusesOpen(document, open)) {
            return unsavedEdits(document);
        }

        return reload(&open.path);
    }

    Str SessionRequests::run(const DiscardEdits&) {
        return reload(nullptr);
    }

    Str SessionRequests::run(const StartPlay& start) {
        if(play != nullptr)
            return "already playing: stop first";

        RAII<GameSession> made;
        try {
            auto scene = saveScene(document.Session().GetWorld());
            made = makePlay();
            made->Load(std::move(scene));
            made->SetPaused(start.paused);
        }
        catch(const std::exception& error) {
            const auto reason = std::format("cannot play: {}", error.what());
            LOG_ERROR("Editor", "{}", reason);

            return reason;
        }

        play = std::move(made);
        tab = ViewTab::Game;
        bindings.Show(*play, tab);
        bindings.Lock(play.get());

        return {};
    }

    Str SessionRequests::run(const StopPlay&) {
        stopPlay();

        return {};
    }

    Str SessionRequests::run(const ShowTab& request) {
        show(request.tab);

        return {};
    }

    Str SessionRequests::reload(const std::filesystem::path* file) {
        stopPlay();

        const auto target = file != nullptr ? *file : document.Path();
        auto loaded =
            file != nullptr ? document.Load(target) : document.LoadSaved();
        if(!loaded) {
            const auto error = std::format(
                "cannot load {}: {}",
                toUTF8String(target),
                loaded.error()
            );
            LOG_ERROR("Editor", "{}", error);

            return error;
        }

        bindings.Unbind();
        auto old = document.Adopt(std::move(*loaded), target);
        bindings.Bind(document.Session());
        old.reset();

        return {};
    }

    void SessionRequests::stopPlay() {
        if(play == nullptr)
            return;

        show(ViewTab::Scene);
        bindings.Lock(nullptr);
        play.reset();
    }

    void SessionRequests::show(ViewTab next) {
        tab = next;
        bindings.Show(
            tab == ViewTab::Game && play != nullptr ? *play
                                                    : document.Session(),
            tab
        );
    }
}
