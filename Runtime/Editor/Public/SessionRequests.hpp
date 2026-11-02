#pragma once

#include <deque>
#include <filesystem>
#include <functional>
#include <variant>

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

    using SessionRequest = std::variant<OpenScene, DiscardEdits>;
    // empty: it ran; else why not
    using RequestDone = std::move_only_function<void(const Str& error)>;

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
    };

    // The requests that change the document's session, run one at a time at
    // the frame boundary.
    class SessionRequests {
    private:
        struct Pending {
            SessionRequest request;
            RequestDone done;
        };

        SceneDocument& document;
        SessionBindings& bindings;
        std::deque<Pending> queue;

    public:
        SessionRequests(SceneDocument& document, SessionBindings& bindings)
            : document(document), bindings(bindings) {}

        void Push(SessionRequest request, RequestDone done);
        // at most one, so each load has its frame's staging budget; a load
        // waits at the head while the geometry freed before it is in flight
        void RunNext();
    };
}
