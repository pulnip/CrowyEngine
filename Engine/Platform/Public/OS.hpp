#pragma once

#include <memory>

#include "InputEvent.hpp"
#include "Primitives.hpp"
#include "RHIFWD.hpp"
#include "Semantics.hpp"

namespace Crowy
{
    class FrameClock;
    class MainLoop;
    class InputProvider;

    struct RuntimeConfig;

    class OS {
    private:
        class Impl;
        RAII<Impl> impl;

        static OS* singleton;

    public:
        OS(const RuntimeConfig&, RHIDevice&);
        ~OS();
        CROWY_DECLARE_PINNED(OS)

        void Run(MainLoop&);

        RHIDevice& Device() const noexcept;
        const RuntimeConfig& Config() const noexcept;
        FrameClock& Clock() noexcept;

        inline static OS* Get() { return singleton; }

        const InputProvider& GetInputProvider() const noexcept;
        InputStatus ReadInput() const noexcept;

        // Config() keeps the configured one
        void SetWindowTitle(StrView title);

        void PushInput(const InputEvent&);
    };

#define OS_ *OS::Get()
}
