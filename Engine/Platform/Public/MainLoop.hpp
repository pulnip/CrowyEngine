#pragma once

#include "Primitives.hpp"
#include "RHIDefinitions.hpp"
#include "RHIFWD.hpp"
#include "Semantics.hpp"

namespace Crowy
{
    class InputProvider;
    struct FrameReport;

    class MainLoop {
    public:
        CROWY_DECLARE_INTERFACE(MainLoop)

        void Init(RHIDevice& device, RHISwapchain& swapchain) {
            init(device, swapchain);
        }

        void NewFrame() { newFrame(); }

        void ProcessInput(const InputProvider& input) { processInput(input); }

        void Update(f64 deltaTime, f64 elapsedTime) {
            update(deltaTime, elapsedTime);
        }

        bool WantsRelativeMouse() { return wantsRelativeMouse(); }

        void Record(
            RHICommandList& cmdList,
            const RHIColorAttachment& backBuffer
        ) {
            record(cmdList, backBuffer);
        }

        void EndFrame(const FrameReport& report) { endFrame(report); }

        void Finalize() { finalize(); }

        void Resize(u32 width, u32 height) { resize(width, height); }

        // empty to let the loop end; asked of a window close and the quit verb,
        // not of a counted run's end
        Str QuitRefusal() { return quitRefusal(); }

        // a window close that QuitRefusal turned down
        void WindowCloseRefused() { windowCloseRefused(); }

    private:
        virtual void init(RHIDevice&, RHISwapchain& swapchain) {}

        // before the frame reads any input; a held loop calls it too
        virtual void newFrame() {}

        virtual void processInput(const InputProvider&) {}

        virtual void update(f64 deltaTime, f64 elapsedTime) {}

        virtual bool wantsRelativeMouse() { return false; }

        // inside the command list the loop opens and closes; the app puts the
        // back buffer's barriers in itself
        virtual void record(
            RHICommandList&,
            const RHIColorAttachment& backBuffer
        ) = 0;

        virtual void endFrame(const FrameReport&) {}

        virtual void finalize() {}

        virtual void resize(u32 width, u32 height) {}

        virtual Str quitRefusal() { return {}; }

        virtual void windowCloseRefused() {}
    };
}
