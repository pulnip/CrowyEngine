crowy_declare_example(Island
    TEST app
SOURCES
    Island.cpp
    IslandMeshes.cpp
DEPENDS
    Crowy::Effects
    Crowy::WorldEffects
    Crowy::WorldRender
    Crowy::SampleRenderApp
)

crowy_declare_check(IslandCheck
    TEST gpu
SOURCES
    IslandCheck.cpp
DEPENDS
    Crowy::Effects
)
target_include_directories(IslandCheck
PRIVATE
    "${CMAKE_SOURCE_DIR}/Engine/Effects/Check"
)
