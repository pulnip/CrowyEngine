#pragma once

#include "Primitives.hpp"
#include "RHICommandList.hpp"
#include "Semantics.hpp"

namespace Crowy
{
    // shown by PIX and RenderDoc
    class RHIEventScope {
    private:
        RHICommandList& cmdList;

    public:
        RHIEventScope(RHICommandList& cmdList, CStr name)
            : cmdList(cmdList) {
            cmdList.BeginEvent(name);
        }
        ~RHIEventScope() { cmdList.EndEvent(); }
        CROWY_DECLARE_PINNED(RHIEventScope)
    };
}
