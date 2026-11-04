crowy_declare_module(Platform
PUBLIC
    Crowy::Core
    Crowy::Serialization
    Crowy::RHI
PRIVATE
    SDL3::SDL3
    imgui
    Crowy::Log
)

crowy_declare_private_interface(Platform)

if(CROWY_ENABLE_TEST)
    # the input tests drive the SDL provider through its events
    crowy_declare_test(Platform
        DIRECTORY Test
        DEPENDS
            Crowy::Platform::Private
            SDL3::SDL3
        LABELS "unit"
    )
endif()
