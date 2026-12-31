crowy_declare_module(Remote
PUBLIC
    Crowy::Core
    Crowy::Reflection
    Crowy::Serialization
PRIVATE
    Crowy::Log
)

if(WIN32)
    target_link_libraries(CrowyRemote
    PRIVATE
        ws2_32
    )
endif()

crowy_declare_private_interface(Remote)

if(CROWY_ENABLE_TEST)
    crowy_declare_test(Remote
        DIRECTORY Test
        DEPENDS Crowy::Remote::Private
        LABELS "unit"
    )

    add_subdirectory(Sample)
endif()
