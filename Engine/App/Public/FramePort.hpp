#pragma once

#include <functional>
#include <vector>

#include "CommandPort.hpp"
#include "FrameCaptures.hpp"
#include "Primitives.hpp"
#include "Semantics.hpp"

namespace Crowy
{
    class FrameClock;

    using CommandPortPtr = RAII<CommandPort>;
    // why the loop may not end now, empty to let it
    using QuitAsk = std::function<Str()>;

    class FramePort {
    private:
        struct PendingWait {
            u64 frame = 0;
            Reply reply;
        };

        const FrameCaptures& captures;
        QuitAsk quitRefusal;
        // null when disabled; Status().server is BindFailed when no port could
        // bind
        CommandPortPtr port;
        std::vector<PendingWait> pendingWaits;

    public:
        ~FramePort() = default;
        CROWY_DECLARE_PINNED(FramePort)

        FramePort(const FrameCaptures& captures, QuitAsk quitRefusal);

        void Open();
        void RegisterVerbs();
        // throws without a bound port to release it
        void Hold();
        // throws without a bound port to push its input
        void CheckPortInput() const;
        void Drain();

        CommandPort* Port() noexcept { return port.get(); }

    private:
        FrameClock& clock() const;
        DOM::Table status() const;
        void answerWaits();
    };
}
