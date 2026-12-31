crowy_declare_module(WorldRender
WHOLE_ARCHIVE
PUBLIC
    Crowy::Render
    Crowy::World
PRIVATE
    Crowy::Log
)

if(CROWY_ENABLE_TEST)
    crowy_declare_test(WorldRender
        DIRECTORY Test
        DEPENDS
            Crowy::Scene
            Crowy::WorldRender
        LABELS "unit"
    )
    target_compile_definitions(CrowyWorldRenderTest
    PRIVATE
        CROWY_HELLO_SCENE_FILE="${PROJECT_SOURCE_DIR}/Engine/Scene/Sample/HelloScene.json"
        CROWY_PLAYGROUND_SCENE_FILE="${PROJECT_SOURCE_DIR}/Engine/Render/Sample/Playground/Playground.json"
        CROWY_ENGINE_ROOT="${PROJECT_SOURCE_DIR}/Engine"
    )
endif()
