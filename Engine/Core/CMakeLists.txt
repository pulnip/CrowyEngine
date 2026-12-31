crowy_declare_module(Core)

if(CROWY_ENABLE_TEST)
    crowy_declare_test(Core
        DIRECTORY Test
        DEPENDS Crowy::Core
        LABELS "unit"
    )
    crowy_declare_refusal(Core
        SOURCES
            Refusal/UnhandledEnumValue.cpp
            Refusal/UnknownCostName.cpp
        DEPENDS Crowy::Core
    )
endif()
