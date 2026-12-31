crowy_declare_example(HelloScene
    TEST app
SOURCES
    HelloScene.cpp
DEPENDS
    Crowy::Scene
    Crowy::WorldRender
    Crowy::SampleRenderApp
)

add_subdirectory(Backlot)
