#pragma once

#include <memory>
#include <span>
#include <vector>

#include "ComputeKernel.hpp"
#include "Cost.hpp"
#include "FieldBuffer.hpp"
#include "FieldPass.hpp"
#include "FrameGraph.hpp"
#include "ParticleEffects.hpp"
#include "PipelineCache.hpp"
#include "Primitives.hpp"
#include "RHICommandList.hpp"
#include "RHIFWD.hpp"
#include "Semantics.hpp"

namespace Crowy
{
    // step N of an effect, 1/60 s long, depends only on N, its seed and its
    // desc
    class EffectSystem {
    private:
        class Effect {
        public:
            ParticleEffectDesc desc;
            FieldBuffer particles;
            RAII<ComputeKernel> step;
            u32 next = 0;

        public:
            Effect(
                RHIDevice& device,
                ParticleEffectDesc desc,
                RHIResourceUsage reader
            );
        };

        using Effects = std::vector<RAII<Effect>>;
        using Fields = std::vector<FieldBuffer*>;
        using Barriers = std::vector<RHIBufferBarrier>;
        using Kernels = std::vector<RAII<ComputeKernel>>;

    private:
        RHIDevice& device;
        FieldKernels kernels;
        RHIResourceUsage reader = RHIResourceUsage::SampledVertex;
        Effects effects;
        // fields[i] is effects[i]'s particles
        Fields fields;
        EffectView view;
        u32 worldStep = 0;
        Barriers releases;
        bool paused = false;

    public:
        ~EffectSystem();
        CROWY_DECLARE_PINNED(EffectSystem)

        explicit EffectSystem(
            RHIDevice& device,
            RHIResourceUsage reader = RHIResourceUsage::SampledVertex
        );

        void Add(ParticleEffectDesc desc);

        // up to worldStep; a new effect also runs its prewarm, even while
        // paused; returns the hook pass's acquires
        std::span<const RHIBufferBarrier> Simulate(
            RHICommandList& cmdList,
            const EffectView& view,
            u32 worldStep,
            u32 steps
        ) QUADRATIC_IN(effects, steps);
        // in the order added; returns how many draws
        u32 Draw(
            RHICommandList& cmdList,
            const HookPassContext& context,
            PipelineCache& pipelines
        );

        // all or none; returns how many
        usize ReloadKernels();

        void SetPaused(bool paused) noexcept { this->paused = paused; }
        bool Paused() const noexcept { return paused; }
        FieldBuffer& Particles(StrView name);
        u32 Steps(StrView name) const;
        // a move reaches the next step and draw, but not the particles already
        // born
        Vec3 Origin(StrView name) const;
        void SetOrigin(StrView name, Vec3 origin);

    private:
        EffectPush pushOf(Effect& effect) const;
        Effect& find(StrView name) const;
    };
}
