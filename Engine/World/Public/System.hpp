#pragma once

#include <array>
#include <vector>

#include "Primitives.hpp"

namespace Crowy
{
    class World;

    // the FixedUpdate phases run once per fixed tick
    enum class Phase : u8 {
        Input,
        PreFixedUpdate,
        Physics,
        PostFixedUpdate,
        Update,
        Sync,
        Extract,
    };

    inline constexpr usize PhaseCount = static_cast<usize>(Phase::Extract) + 1;

    struct FrameTime {
        f64 realSeconds = 0.0;
        // one fixed tick in a FixedUpdate phase
        f64 gameSeconds = 0.0;
        // the running one included
        u64 tick = 0;
    };

    using SystemFn = void (*)(World&, const FrameTime&);
    using SystemNames = std::vector<Str>;

    struct SystemDesc {
        Str name;
        Phase phase = Phase::Update;

        SystemFn run = nullptr;
        // systems of the same phase that run before this one
        SystemNames after;
        // left out of a World that only edits
        bool gameplay = false;
    };

    using SystemDescs = std::vector<SystemDesc>;
    using PhaseSchedule = std::array<std::vector<SystemFn>, PhaseCount>;

    // systems that `after` leaves tied go by name
    PhaseSchedule scheduleSystems(const SystemDescs& systems);

    class SystemRegistry {
    private:
        SystemDescs systems;

    public:
        static SystemRegistry& Global();

        void Add(SystemDesc system);

        const SystemDescs& All() const noexcept { return systems; }

        SystemRegistry WithoutGameplay() const;
    };

    class SystemBuilder {
    private:
        SystemDesc system;

    public:
        SystemBuilder(CStr name, Phase phase, SystemFn run);

        SystemBuilder& After(CStr name);
        SystemBuilder& Gameplay();

        bool Build();
    };
}

// clang-format off
#define CROWY_SYSTEM(NAME, PHASE, FN) \
namespace{ \
    const auto Is##NAME##SystemRegistered = \
        ::Crowy::SystemBuilder(#NAME, ::Crowy::Phase::PHASE, FN)

#define CROWY_SYSTEM_END(NAME) \
        .Build(); \
}
// clang-format on
