#pragma once

#include <memory>

#include <Jolt/Jolt.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Core/TempAllocator.h>

#include "PhysicsRuntime.hpp"
#include "Primitives.hpp"
#include "Semantics.hpp"

namespace Crowy
{
    // set up before anything else allocates through Jolt, torn down last
    class JoltGlobals {
    private:
        RAII<JPH::Factory> factory;

    public:
        JoltGlobals();
        ~JoltGlobals();
        CROWY_DECLARE_PINNED(JoltGlobals)
    };

    class PhysicsRuntime::Impl {
    public:
        JoltGlobals globals;
        JPH::TempAllocatorImpl tempAllocator;
        JPH::JobSystemThreadPool jobSystem;
        usize worldCount = 0;

    public:
        ~Impl();
        CROWY_DECLARE_PINNED(Impl)

        explicit Impl(const PhysicsRuntimeDesc& desc);
    };
}
