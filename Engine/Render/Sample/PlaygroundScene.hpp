#pragma once

#include <array>
#include <optional>
#include <span>
#include <vector>

#include "CommandPort.hpp"
#include "EnumUtil.hpp"
#include "FlyCamera.hpp"
#include "InputProvider.hpp"
#include "LinearAlgebra.hpp"
#include "MaterialAsset.hpp"
#include "PrimitiveActors.hpp"
#include "Primitives.hpp"
#include "RenderApp.hpp"
#include "SceneViewEditor.hpp"
#include "StatsOverlay.hpp"
#include "UIRenderer.hpp"
#include "World.hpp"

namespace Crowy
{
    inline constexpr u32 PlaygroundChartRows = 2;
    inline constexpr u32 PlaygroundChartColumns = 5;

    // Free leaves the camera where it is
    enum class CameraBookmark : u32 {
        Free,
        Overview,
        Scale,
        Emissive,
        Materials,
        Glass,
        DoubleSided,
    };

    // clang-format off
    CROWY_ENUM_BEGIN(CameraBookmark)
        CROWY_ENUM_VALUE(Free)
        CROWY_ENUM_VALUE(Overview)
        CROWY_ENUM_VALUE(Scale)
        CROWY_ENUM_VALUE(Emissive)
        CROWY_ENUM_VALUE(Materials)
        CROWY_ENUM_VALUE(Glass)
        CROWY_ENUM_VALUE(DoubleSided)
    CROWY_ENUM_END()
    // clang-format on

    // exposed as `bookmarks`; writing `current` snaps the camera, even to the
    // bookmark it already names
    struct CameraBookmarks {
        CameraBookmark current = CameraBookmark::Overview;
    };

    enum class ChartShading : u32 {
        PBR,
        Toon,
        Unlit,
    };

    // clang-format off
    CROWY_ENUM_BEGIN(ChartShading)
        CROWY_ENUM_VALUE(PBR)
        CROWY_ENUM_VALUE(Toon)
        CROWY_ENUM_VALUE(Unlit)
    CROWY_ENUM_END()
    // clang-format on

    // exposed as `shading`; writing `chart` relinks the chart's materials
    struct PlaygroundShading {
        ChartShading chart = ChartShading::PBR;
    };

    struct PlaygroundMaterials {
        MaterialAssetHandle floor;
        MaterialAssetHandle wall;
        MaterialAssetHandle block;
        // 1, 4 and 16
        std::array<MaterialAssetHandle, 3> emissive;
        // front row then back row, roughness rising left to right
        std::array<
            MaterialAssetHandle,
            PlaygroundChartRows * PlaygroundChartColumns>
            chart;
        std::array<MaterialAssetHandle, 3> bars;
        MaterialAssetHandle doubleSided;
        MaterialAssetHandle translucent;
    };

    // in metres, every box face on the 0.25 m grid the floor draws
    class PlaygroundScene: public RenderApp {
    private:
        // the tone map gives back the bytes (98, 116, 140), clear of every
        // rounding edge
        static constexpr Color SkyRadiance{0.139f, 0.212f, 0.356f, 1.0f};

        static constexpr auto PanelToggleKey = KeyCode::P;
        static constexpr auto StatsToggleKey = KeyCode::I;

        struct InspectedTarget {
            Str portName;
            Str label;
            PropertyTarget target;
            DirtyCallback onChange;
        };

        struct CameraPose {
            Vec3 position;
            f32 yaw = 0.0f;
            f32 pitch = 0.0f;
        };

    private:
        PrimitiveActors primitiveActors;
        World world;
        // before the panel, whose rotation fields point into it
        std::optional<SceneViewEditor> sceneView;

        RAII<UIRenderer> uiRenderer;
        // a value changed behind the panel's widgets, which seed only when they
        // are built
        bool panelDirty = false;
        Widget panel = Column({});
        std::vector<InspectedTarget> inspected;
        RenderDebug shownDebug;
        CameraBookmarks bookmarks;
        PlaygroundShading shading;
        ActorId cameraActor;
        FlyState fly;
        PlaygroundMaterials materials;

        StatsOverlay statsOverlay;
        // last, so the port lets go of the members above before they go
        PortExposures exposures;

    public:
        ~PlaygroundScene() override = default;
        CROWY_DECLARE_PINNED(PlaygroundScene)

        explicit PlaygroundScene(const Config& config = MakeConfig());

    protected:
        static Config MakeConfig();
        static FlyCamera::Config MakeCamera();
        static EditorCut MakeSceneCut();

    private:
        static CStr moduleOf(ChartShading chart);
        static std::optional<CameraPose> poseOf(CameraBookmark bookmark);

        // after the scene file loads, before its rows land
        virtual void restyleMaterials(
            RenderScene&,
            const PlaygroundMaterials&,
            PlaygroundShading&
        ) {}

        void buildGeometry(GeometryPool&) override {}
        void extractScene(RenderScene& scene) override;
        void pollInput(const InputProvider& input) override;
        void updateScene(f64 seconds) override;
        void initUI(RHIDevice& device, const OverlayFormats& formats) override;
        std::span<const RHITextureBarrier> prepareUI(
            RHICommandList& cmdList
        ) override;
        void recordUI(RHICommandList& cmdList) override;

        Widget buildPanel();
        PropertyTarget materialTarget(MaterialHandle handle);
        Widget debugSection();
        void inspect(RenderScene& scene, ActorId sun, ActorId lamp);
        void linkChartShading();
        void snapCamera();
        void applyLook();
    };
}
