crowy_declare_module(Session
PUBLIC
    Crowy::Core
    Crowy::Render
    Crowy::Scene
    Crowy::World
    Crowy::WorldEffects
    Crowy::WorldRender
PRIVATE
    Crowy::Log
)

if(CROWY_ENABLE_TEST)
    crowy_declare_test(Session
        DIRECTORY Test
        DEPENDS
            Crowy::Session
            Crowy::RHITestSupport
        LABELS "unit"
    )
    target_compile_definitions(CrowySessionTest
    PRIVATE
        CROWY_ENGINE_ROOT="${PROJECT_SOURCE_DIR}/Engine"
    )
endif()
