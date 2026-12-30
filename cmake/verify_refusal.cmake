# The compiler launcher of crowy_declare_refusal: runs the compile it is
# given, then writes the object file, which a source full of expected errors
# never produces.
#
# usage: cmake -P verify_refusal.cmake -- <compiler> <arguments>...

set(COMMAND_LINE "")
set(OBJECT "")
set(PAST_SEPARATOR FALSE)
set(NEXT_IS_OBJECT FALSE)
math(EXPR LAST "${CMAKE_ARGC} - 1")
foreach(INDEX RANGE ${LAST})
    set(ARGUMENT "${CMAKE_ARGV${INDEX}}")
    if(NOT PAST_SEPARATOR)
        if(ARGUMENT STREQUAL "--")
            set(PAST_SEPARATOR TRUE)
        endif()
        continue()
    endif()

    if(NEXT_IS_OBJECT)
        set(OBJECT "${ARGUMENT}")
        set(NEXT_IS_OBJECT FALSE)
    elseif(ARGUMENT STREQUAL "-o")
        set(NEXT_IS_OBJECT TRUE)
    elseif(ARGUMENT MATCHES "^[-/]Fo(.+)$")
        set(OBJECT "${CMAKE_MATCH_1}")
    endif()
    # a trailing backslash would escape the list's separator
    string(REGEX REPLACE "\\\\$" "/" ARGUMENT "${ARGUMENT}")
    list(APPEND COMMAND_LINE "${ARGUMENT}")
endforeach()

if(NOT OBJECT)
    message(FATAL_ERROR "no object file in the compile command")
endif()

execute_process(COMMAND ${COMMAND_LINE} RESULT_VARIABLE RESULT)
if(NOT RESULT EQUAL 0)
    file(REMOVE "${OBJECT}")
    message(FATAL_ERROR "the compiler did not refuse this file as it says")
endif()
file(TOUCH "${OBJECT}")
