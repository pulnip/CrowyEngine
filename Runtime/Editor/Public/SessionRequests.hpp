#pragma once

#include <deque>
#include <filesystem>
#include <functional>
#include <utility>
#include <variant>

#include "EnumUtil.hpp"
#include "GameSession.hpp"
#include "Primitives.hpp"
#include "SceneDocument.hpp"
#include "Semantics.hpp"
#include "WorldSession.hpp"

namespace Crowy
{
    struct OpenScene {
        std::filesystem::path path;
        // a dirty document refuses the open unless the edits are dropped
        bool dropEdits = false;
    };

    // reloads what was last saved
    struct DiscardEdits {};

    // plays the document as it stands, saved or not
    struct StartPlay {
        // the first frame held until the game clock is let go
        bool paused = false;
    };

    // ignored when nothing plays
    struct StopPlay {};

    enum class ViewTab : u8 { Scene, Game };

    // clang-format off
    CROWY_ENUM_BEGIN(ViewTab)
        CROWY_ENUM_VALUE(Scene)
        CROWY_ENUM_VALUE(Game)
    CROWY_ENUM_END()
    // clang-format on

    // what the center view draws: the Scene tab the document, the Game tab
    // the Play session or, with none, the document through its own camera
    struct ShowTab {
        ViewTab tab = ViewTab::Scene;
    };

    using SessionRequest =
        std::variant<OpenScene, DiscardEdits, StartPlay, StopPlay, ShowTab>;
    // why a request did not run, when a person may settle it
    enum class Refusal : u8 { None, UnsavedEdits };

    // `error` empty: it ran; else why not
    using RequestDone =
        std::move_only_function<void(const Str& error, Refusal refusal)>;

    // why the document's unsaved edits stop an open or a quit
    [[nodiscard]] Str unsavedEdits(const SceneDocument& document);

    // What points into the current session.
    class SessionBindings {
    public:
        CROWY_DECLARE_INTERFACE(SessionBindings)

        // before the session it points at dies
        virtual void Unbind() = 0;
        // draws the session and builds what points into it
        virtual void Bind(WorldSession&) = 0;
        // whether the geometry freed so far has left the pool
        virtual bool FreesLanded() const = 0;
        // the frame draws `drawn` in `tab`; a session that stops being drawn
        // is still alive
        virtual void Show(WorldSession& drawn, ViewTab tab) = 0;
        // the document refuses changes while `playing` is not null, and
        // whatever points into `playing` goes before it dies
        virtual void Lock(GameSession* playing) = 0;
    };

    // The requests that change the document's session or the one drawn, run
    // one at a time at the frame boundary. It owns the Play session.
    class SessionRequests {
    public:
        using PlayMaker = std::function<RAII<GameSession>()>;

    private:
        struct Pending {
            SessionRequest request;
            RequestDone done;
        };

        SceneDocument& document;
        SessionBindings& bindings;
        PlayMaker makePlay;
        std::deque<Pending> queue;
        RAII<GameSession> play;
        ViewTab tab = ViewTab::Scene;

    public:
        SessionRequests(
            SceneDocument& document,
            SessionBindings& bindings,
            PlayMaker makePlay
        )
            : document(document),
              bindings(bindings),
              makePlay(std::move(makePlay)) {}

        void Push(SessionRequest request, RequestDone done);
        // at most one, so each load has its frame's staging budget; a load
        // waits at the head while the geometry freed before it is in flight
        void RunNext();

        GameSession* Playing() noexcept { return play.get(); }
        ViewTab Tab() const noexcept { return tab; }

    private:
        bool loads(const SessionRequest& request) const;
        Str run(const OpenScene& open);
        Str run(const DiscardEdits&);
        Str run(const StartPlay& start);
        Str run(const StopPlay&);
        Str run(const ShowTab& show);
        // Play stops first; no file reloads what was last saved
        Str reload(const std::filesystem::path* file);
        void stopPlay();
        void show(ViewTab next);
    };
}
