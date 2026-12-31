#pragma once

#include <deque>
#include <vector>

#include "Function.hpp"
#include "Primitives.hpp"

namespace Crowy
{
    // a reclaim waits in `pending` until the next OnSubmit() ties it to a
    // submission
    class RHIRetireQueue {
    public:
        using Reclaim = std::move_only_function<void()>;

    private:
        struct Entry {
            u64 tag;
            Reclaim reclaim;
        };

        std::vector<Reclaim> pending;
        std::deque<Entry> tagged;

    public:
        void Defer(Reclaim reclaim);

        void OnSubmit(u64 value);

        void Collect(u64 completed);

        // only once the GPU can no longer read any of it
        void CollectAll();
    };
}
