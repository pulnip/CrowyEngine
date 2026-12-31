# the editor's document and modes hold rules a window run cannot corner
crowy_declare_module(EditorApp
PUBLIC
    Crowy::Asset
    Crowy::Core
    Crowy::Editor
    Crowy::Log
    Crowy::Session
    Crowy::UI
    imgui
PRIVATE
    Crowy::Scene
    Crowy::Serialization
)

# opens a scene file for editing in a Scene View, in memory
crowy_declare_runtime(Editor
SOURCES
    Editor.cpp
DEPENDS
    Crowy::App
    Crowy::Editor
    Crowy::EditorApp
    Crowy::Session
)

if(CROWY_ENABLE_TEST)
    crowy_declare_test(EditorApp
        DIRECTORY Test
        DEPENDS
            Crowy::EditorApp
            Crowy::RHITestSupport
            Crowy::Scene
        LABELS "unit"
    )
    # the engine: mount the built-in materials resolve against
    target_compile_definitions(CrowyEditorAppTest
    PRIVATE
        CROWY_ENGINE_ROOT="${PROJECT_SOURCE_DIR}/Engine"
    )
endif()
