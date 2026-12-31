#pragma once

#include <vector>

#include "Terrain.hpp"
#include "Widget.hpp"

namespace Crowy
{
    struct TerrainDebug {
        bool showNormals = false;
        bool wireframe = false;
    };

    struct TerrainStats {
        u32 vertexCount = 0;
        u32 triangleCount = 0;
        f64 frameTimeMs = 0.0;
    };

    struct TerrainState {
        TerrainParams params;
        TerrainDebug debug;
        TerrainStats stats;

        bool autoRebuild = false;
        bool paramsDirty = false;
        bool rebuildRequested = false;
        // a parameter changed outside its widget
        bool panelDirty = false;

        bool ShouldRebuild() const noexcept {
            return rebuildRequested || (autoRebuild && paramsDirty);
        }
        void ClearRebuild() noexcept {
            rebuildRequested = false;
            paramsDirty = false;
        }
    };

    class TerrainPanel {
    private:
        TerrainState& state;
        std::vector<Widget> sampleStats;
        Widget widget;

    public:
        // the callbacks and getters capture the state, which must outlive the
        // panel
        TerrainPanel(TerrainState&, std::vector<Widget>&& sampleStats = {});

        Widget& Get();
    };
}
