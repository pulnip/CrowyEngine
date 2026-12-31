#include "TerrainUI.hpp"

#include <algorithm>
#include <utility>

#include "Noise.hpp"

namespace
{
    using namespace Crowy;

    // every parameter control funnels through these, so none can forget
    // paramsDirty
    Widget ParamSlider(
        Str label,
        f32 TerrainParams::* field,
        TerrainState& state,
        f32 min,
        f32 max
    ) {
        return Slider{
            .label = std::move(label),
            .onChanged =
                [&state, field](f32 v) {
                    state.params.*field = v;
                    state.paramsDirty = true;
                },
            .v = state.params.*field,
            .v_min = min,
            .v_max = max
        };
    }

    Widget StatInt(
        Str label,
        const TerrainState& state,
        u32 TerrainStats::* field
    ) {
        return IntField{.label = std::move(label), .get = [&state, field] {
                            return static_cast<int>(state.stats.*field);
                        }};
    }

    Widget StatFloat(
        Str label,
        const TerrainState& state,
        f64 TerrainStats::* field
    ) {
        return FloatField{.label = std::move(label), .get = [&state, field] {
                              return static_cast<f32>(state.stats.*field);
                          }};
    }

    Widget BuildPanel(
        TerrainState& state,
        const std::vector<Widget>& sampleStats
    ) {
        std::vector<Widget> children{
            Text{.data = "Terrain Params"},
            IntField{
                .label = "seed",
                .onChanged =
                    [&state](int v) {
                        state.params.seed = static_cast<u32>(v);
                        state.paramsDirty = true;
                    },
                .v = static_cast<int>(state.params.seed)
            },
            TextButton{
                .label = "Randomize",
                .onPressed =
                    [&state]() {
                        // xorshift32 on the live seed; 0 is a fixed point,
                        // hence the nudge
                        u32 s = state.params.seed != 0 ? state.params.seed : 1u;
                        s ^= s << 13;
                        s ^= s >> 17;
                        s ^= s << 5;
                        state.params.seed = s;

                        state.paramsDirty = true;
                        state.panelDirty = true;
                    }
            },
            IntField{
                .label = "octaves",
                .onChanged =
                    [&state](int v) {
                        const int clamped =
                            std::clamp(static_cast<u32>(v), 1u, MAX_OCTAVES);
                        // the field shows the typed value until the tree is
                        // rebuilt
                        if(clamped != v)
                            state.panelDirty = true;

                        state.params.octaves = clamped;
                        state.paramsDirty = true;
                    },
                .v = static_cast<i32>(state.params.octaves)
            },
            ParamSlider("freq", &TerrainParams::freq, state, 0.002f, 0.08f),
            // height caps keep the surface inside the grid
            ParamSlider(
                "heightBase",
                &TerrainParams::heightBase,
                state,
                4.0f,
                48.0f
            ),
            ParamSlider(
                "heightAmp",
                &TerrainParams::heightAmp,
                state,
                0.0f,
                24.0f
            ),

            Text{.data = "Cave Params"},
            ParamSlider(
                "caveFreq",
                &TerrainParams::caveFreq,
                state,
                0.01f,
                0.2f
            ),
            ParamSlider(
                "caveThreshold",
                &TerrainParams::caveThreshold,
                state,
                0.0f,
                1.0f
            ),
            // the useful range starts around 60 - see TerrainParams for why
            ParamSlider(
                "caveStrength",
                &TerrainParams::caveStrength,
                state,
                0.0f,
                200.0f
            ),

            Text{.data = "Rebuild"},
            TextButton{
                .label = "Rebuild",
                .onPressed = [&state]() { state.rebuildRequested = true; }
            },
            Checkbox{
                .label = "auto-rebuild",
                .onChanged = [&state](bool v) { state.autoRebuild = v; },
                .v = state.autoRebuild
            },

            Text{.data = "Debug"},
            Checkbox{
                .label = "normals",
                .onChanged = [&state](bool v) { state.debug.showNormals = v; },
                .v = state.debug.showNormals
            },
            Checkbox{
                .label = "wireframe",
                .onChanged = [&state](bool v) { state.debug.wireframe = v; },
                .v = state.debug.wireframe
            },

            Text{.data = "Stats"},
            StatInt("vertices", state, &TerrainStats::vertexCount),
            StatInt("triangles", state, &TerrainStats::triangleCount),
            StatFloat("frame (ms)", state, &TerrainStats::frameTimeMs)
        };

        children.append_range(sampleStats);

        return Column(std::move(children));
    }
}

namespace Crowy
{
    TerrainPanel::TerrainPanel(
        TerrainState& state,
        std::vector<Widget>&& sampleStats
    )
        : state(state),
          sampleStats(std::move(sampleStats)),
          widget(BuildPanel(state, this->sampleStats)) {}

    Widget& TerrainPanel::Get() {
        if(state.panelDirty) {
            widget = BuildPanel(state, sampleStats);
            state.panelDirty = false;
        }

        return widget;
    }
}
