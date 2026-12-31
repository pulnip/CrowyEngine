crowy_declare_module(Effects
PUBLIC
    Crowy::Core
    Crowy::RHI
    Crowy::Render
)
target_include_directories(CrowyEffects
PUBLIC
    ${PROJECT_SOURCE_DIR}/Engine/Effects/Shader
)

if(CROWY_ENABLE_TEST)
    crowy_declare_test(Effects
        DIRECTORY Test
        DEPENDS
            Crowy::Effects
            Crowy::RHITestSupport
        LABELS "unit"
    )

    add_subdirectory(Check)
    add_subdirectory(Sample)
endif()
