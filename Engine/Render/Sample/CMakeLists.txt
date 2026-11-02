if(CROWY_ENABLE_PHYSICS)
    add_subdirectory(PhysicsSync)
endif()

# the sample class every windowed render sample, spike and the Island derive,
# and the cameras they share
crowy_declare_sample_library(RenderApp
    TEST_DIRECTORY Test
    TEST_LABELS "unit"
SOURCES
    FlyCamera.cpp
    FlyControl.cpp
    OrbitCamera.cpp
    RenderApp.cpp
PUBLIC
    Crowy::App
PRIVATE
    Crowy::Log
TEST_DEPENDS
    Crowy::WorldRender
)

crowy_declare_example(TenThousandBlocks
SOURCES
    TenThousandBlocks.cpp
DEPENDS
    Crowy::WorldRender
    Crowy::SampleRenderApp
)

crowy_declare_example(CornellRoom
SOURCES
    CornellRoom.cpp
DEPENDS
    Crowy::SampleScene
    Crowy::SampleRenderApp
)

crowy_declare_example(Playground
    TEST app
SOURCES
    PlaygroundScene.cpp
    Playground.cpp
DEPENDS
    Crowy::Editor
    Crowy::Reflection
    Crowy::Scene
    Crowy::WorldRender
    Crowy::SampleRenderApp
)

crowy_declare_example(ToonPlayground
SOURCES
    PlaygroundScene.cpp
    ToonPlayground.cpp
DEPENDS
    Crowy::Editor
    Crowy::Reflection
    Crowy::Scene
    Crowy::WorldRender
    Crowy::SampleRenderApp
)

if(CROWY_ENABLE_PHYSICS)
    # the physics puzzles on a floor of their own, drawn one way through the
    # PhysicsSync glue
    crowy_declare_example(PhysicsPlayground
        TEST app
        # past the 90-frame lead-in, so the run steps the puzzles too
        FRAMES 120
    SOURCES
        PhysicsPlayground.cpp
    DEPENDS
        Crowy::Reflection
        Crowy::SamplePhysicsSync
        Crowy::SamplePuzzle
        Crowy::SampleRenderApp
    )
endif()
