# the film set the importer and its tests read, a sibling checkout with Git
# LFS; tests skip when it is missing
cmake_path(ABSOLUTE_PATH CMAKE_SOURCE_DIR NORMALIZE OUTPUT_VARIABLE CROWY_SOURCE_PARENT)
cmake_path(GET CROWY_SOURCE_PARENT PARENT_PATH CROWY_SOURCE_PARENT)
set(CROWY_BACKLOT_DIR "${CROWY_SOURCE_PARENT}/Backlot" CACHE PATH "Backlot's checkout")

# Backlot's film set as scene content, read from the checkout's own scene
# file; nothing else in Scene sees that reader
crowy_declare_sample_library(BacklotImport
    TEST_DIRECTORY Test
    TEST_LABELS "unit"
SOURCES
    BacklotImport.cpp
    StageDocument.cpp
    StageLoad.cpp
    StageScene.cpp
PUBLIC
    Crowy::Content
    Crowy::Core
    Crowy::Render
    Crowy::Scene
    Crowy::Serialization
    Crowy::WorldRender
TEST_DEPENDS
    Crowy::RenderTestSupport
    Crowy::Scene
    Crowy::WorldRender
)

# computes and writes files, so it opens no window
crowy_declare_example(ImportBacklot
    HEADLESS
SOURCES
    ImportBacklot.cpp
DEPENDS
    Crowy::SampleBacklotImport
    Crowy::Scene
    Crowy::WorldRender
)
set_source_files_properties(ImportBacklot.cpp
PROPERTIES
    COMPILE_DEFINITIONS "CROWY_BACKLOT_DIR=\"${CROWY_BACKLOT_DIR}\""
)

if(CROWY_ENABLE_TEST)
    # the imported set against the copy of the source it was made from, so it
    # needs no Backlot checkout
    crowy_declare_test(SampleBacklotContent
        DIRECTORY ContentTest
        DEPENDS
            Crowy::Core
            Crowy::Log
            Crowy::RHITestSupport
            Crowy::Serialization
            Crowy::Session
        LABELS "content"
    )
    target_compile_definitions(CrowySampleBacklotContentTest
    PRIVATE
        CROWY_CONTENT_ROOT="${CMAKE_SOURCE_DIR}/Content"
        CROWY_ENGINE_ROOT="${PROJECT_SOURCE_DIR}/Engine"
    )

    # the real film set, read in place; without it the binary exits 77
    # before any test runs, which ctest reports as skipped
    crowy_declare_test(SampleBacklotSource
        DIRECTORY SourceTest
        DEPENDS Crowy::SampleBacklotImport
        LABELS "content"
    )
    target_compile_definitions(CrowySampleBacklotSourceTest
    PRIVATE
        CROWY_BACKLOT_DIR="${CROWY_BACKLOT_DIR}"
        CROWY_ENGINE_PROBE="${CMAKE_SOURCE_DIR}/Engine/Content/Test/Data/AxisProbe.fbx"
    )
    set_tests_properties(CrowySampleBacklotSourceTest
    PROPERTIES
        SKIP_RETURN_CODE 77
    )
endif()
