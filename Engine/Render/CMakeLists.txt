# No Crowy::World: a transform arrives here as a Mat4 and a bounding box.
crowy_declare_module(Render
WHOLE_ARCHIVE
PUBLIC
    Crowy::Asset
    Crowy::Content
    Crowy::Core
    Crowy::Reflection
    Crowy::RHI
PRIVATE
    Crowy::Log
)
target_include_directories(CrowyRenderArchive
PUBLIC
    ${PROJECT_SOURCE_DIR}/Engine/Shader
)

if(CROWY_ENABLE_TEST)
    crowy_declare_interface(RenderTestSupport
        DIRECTORY TestSupport
        DEPENDS Crowy::Render
    )

    crowy_declare_test(Render
        DIRECTORY Test
        DEPENDS
            Crowy::Render
            Crowy::RHITestSupport
            Slang::Slang
        LABELS "unit"
    )
    target_compile_definitions(CrowyRenderTest
    PRIVATE
        CROWY_MODEL_TEST_DATA="${PROJECT_SOURCE_DIR}/Engine/Content/Test/Data"
        CROWY_ENGINE_ROOT="${PROJECT_SOURCE_DIR}/Engine"
    )
    crowy_declare_refusal(Render
        SOURCES Refusal/ExtentAsTarget.cpp
        DEPENDS Crowy::Render
    )

    add_subdirectory(Sample)
    add_subdirectory(Spike)
endif()
