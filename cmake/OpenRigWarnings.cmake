# Strict warnings for OpenRig's own sources only. JUCE, NAM and other
# third-party code compile into the same targets, so the flags are set per
# source file instead of per target.
function(openrig_strict_sources)
    if(MSVC)
        set(flags /W4)
        if(OPENRIG_WERROR)
            list(APPEND flags /WX)
        endif()
    else()
        set(flags -Wall -Wextra -Wshadow -Wnon-virtual-dtor -Wno-unused-parameter)
        if(OPENRIG_WERROR)
            list(APPEND flags -Werror)
        endif()
    endif()
    foreach(src IN LISTS ARGN)
        set_property(SOURCE "${src}" APPEND PROPERTY COMPILE_OPTIONS ${flags})
    endforeach()
endfunction()
