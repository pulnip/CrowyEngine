# DLLs no target here builds, copied next to every executable
set(CROWY_RUNTIME_FILES ${SLANG_RUNTIME_LIBS})
if(WIN32)
    list(APPEND CROWY_RUNTIME_FILES
        "${AGILITY_SDK_BIN_DIR}/D3D12Core.dll"
        "${AGILITY_SDK_BIN_DIR}/d3d12SDKLayers.dll"
        "${DXCOMPILER_DLL}"
        "${DXIL_DLL}"
    )
endif()

function(crowy_copy_runtime_files TARGET)
    if(NOT CROWY_RUNTIME_FILES)
        return()
    endif()
    add_custom_command(TARGET ${TARGET} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CROWY_RUNTIME_FILES}
            "$<TARGET_FILE_DIR:${TARGET}>"
        VERBATIM
    )
endfunction()

# WHOLE_ARCHIVE: the module registers types or systems from objects nothing
# references, so Crowy::NAME links its archive whole
function(crowy_declare_module NAME)
    cmake_parse_arguments(ARG "WHOLE_ARCHIVE" "" "PUBLIC;PRIVATE" ${ARGN})

    if(ARG_WHOLE_ARCHIVE)
        set(LIBRARY Crowy${NAME}Archive)
    else()
        set(LIBRARY Crowy${NAME})
    endif()

    add_library(${LIBRARY} STATIC)

    file(GLOB_RECURSE PUBLIC_SOURCES
        "Public/*.hpp"
    )
    file(GLOB_RECURSE PRIVATE_SOURCES
        "Private/*.hpp"
        "Private/*.cpp"
    )

    target_sources(${LIBRARY}
    PUBLIC
        ${PUBLIC_SOURCES}
    PRIVATE
        ${PRIVATE_SOURCES}
    )

    target_include_directories(${LIBRARY}
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/Public"
    )

    target_link_libraries(${LIBRARY}
    PUBLIC
        CrowyProjectInterface
        ${ARG_PUBLIC}
    PRIVATE
        ${ARG_PRIVATE}
    )

    if(ARG_WHOLE_ARCHIVE)
        crowy_whole_archive(Crowy${NAME} ${LIBRARY})
    endif()

    add_library(Crowy::${NAME} ALIAS Crowy${NAME})
endfunction()

# NAME links the static ARCHIVE whole, so an object that only registers
# itself, which nothing references, still reaches the executable
function(crowy_whole_archive NAME ARCHIVE)
    add_library(${NAME} INTERFACE)
    target_link_libraries(${NAME}
    INTERFACE
        "$<LINK_LIBRARY:WHOLE_ARCHIVE,${ARCHIVE}>"
    )
endfunction()

function(crowy_declare_private_interface NAME)
    add_library(Crowy${NAME}Private INTERFACE)

    target_include_directories(Crowy${NAME}Private
    INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/Private"
    )

    target_link_libraries(Crowy${NAME}Private
    INTERFACE
        Crowy::${NAME}
    )

    add_library(Crowy::${NAME}::Private ALIAS Crowy${NAME}Private)
endfunction()

function(crowy_declare_interface NAME)
    cmake_parse_arguments(ARG "" "DIRECTORY" "DEPENDS" ${ARGN})

    add_library(Crowy${NAME} INTERFACE)

    file(GLOB INTERFACE_SOURCES
        "${ARG_DIRECTORY}/*.hpp"
    )

    target_sources(Crowy${NAME}
    INTERFACE
        ${INTERFACE_SOURCES}
    )

    target_include_directories(Crowy${NAME}
    INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/${ARG_DIRECTORY}"
    )

    target_link_libraries(Crowy${NAME}
    INTERFACE
        CrowyProjectInterface
        ${ARG_DEPENDS}
    )

    add_library(Crowy::${NAME} ALIAS Crowy${NAME})
endfunction()

# no fused multiply-add, so Windows and the Mac round alike
function(crowy_fp_contract_off TARGET)
    target_compile_options(${TARGET}
    PRIVATE
        $<$<AND:$<CXX_COMPILER_ID:Clang>,$<BOOL:${MSVC}>>:/clang:-ffp-contract=off>
        $<$<AND:$<CXX_COMPILER_ID:Clang,AppleClang>,$<NOT:$<BOOL:${MSVC}>>>:-ffp-contract=off>
    )
endfunction()

function(crowy_declare_test NAME)
    cmake_parse_arguments(ARG "" "DIRECTORY" "LABELS;DEPENDS" ${ARGN})

    if(NOT ARG_DIRECTORY)
        set(ARG_DIRECTORY ".")
    endif()

    add_executable(Crowy${NAME}Test)
    crowy_copy_runtime_files(Crowy${NAME}Test)

    file(GLOB TEST_SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/${ARG_DIRECTORY}/*.hpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/${ARG_DIRECTORY}/*.cpp"
    )

    target_sources(Crowy${NAME}Test
    PRIVATE
        ${TEST_SOURCES}
    )

    target_link_libraries(Crowy${NAME}Test
    PUBLIC
        CrowyProjectInterface
    PRIVATE
        GTest::gtest_main
        GTest::gmock_main
        ${ARG_DEPENDS}
    )

    add_test(
        NAME Crowy${NAME}Test
        COMMAND $<TARGET_FILE:Crowy${NAME}Test> --gtest_fail_if_no_test_linked
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    )
    set_tests_properties(Crowy${NAME}Test
    PROPERTIES
        LABELS "${ARG_LABELS}"
    )
endfunction()

# Code the compiler has to refuse. Each `// expected-error {{text}}` in the
# sources names an error of its line; the build fails when one is missing or
# another appears, so a rule that is loosened by accident stops the build.
function(crowy_declare_refusal NAME)
    cmake_parse_arguments(ARG "" "" "SOURCES;DEPENDS" ${ARGN})

    # -verify is clang's own
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        return()
    endif()

    add_library(Crowy${NAME}Refusal OBJECT
        ${ARG_SOURCES}
    )
    target_link_libraries(Crowy${NAME}Refusal
    PRIVATE
        CrowyProjectInterface
        ${ARG_DEPENDS}
    )
    target_compile_options(Crowy${NAME}Refusal
    PRIVATE
        "SHELL:-Xclang -verify"
        "SHELL:-Xclang -verify-ignore-unexpected=warning,note"
    )
    set_target_properties(Crowy${NAME}Refusal
    PROPERTIES
        CXX_COMPILER_LAUNCHER "${CMAKE_COMMAND};-P;${CMAKE_SOURCE_DIR}/cmake/verify_refusal.cmake;--"
    )
endfunction()
