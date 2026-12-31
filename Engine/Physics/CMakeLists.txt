crowy_declare_module(Physics
PUBLIC
    Crowy::Core
PRIVATE
    Crowy::Log
    Jolt
)

crowy_fp_contract_off(CrowyPhysics)

if(CROWY_ENABLE_TEST)
    crowy_declare_test(Physics
        DIRECTORY Test
        DEPENDS Crowy::Physics
        LABELS "unit"
    )
    crowy_fp_contract_off(CrowyPhysicsTest)

    add_subdirectory(Sample/Puzzle)
endif()
