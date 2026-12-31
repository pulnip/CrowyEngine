#include "FrameGraph.hpp"

namespace Crowy
{
    Size2D sizeOf(const FrameGraph& graph) {
        // expected-error@+1 {{cannot initialize a parameter}}
        return graph.TargetSize(BackBufferExtent);
    }

    FrameTargetSize sizeAs() {
        // expected-error@+1 {{no viable conversion}}
        return BackBufferTarget;
    }
}
