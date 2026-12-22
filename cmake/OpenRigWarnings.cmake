# Strict warnings for OpenRig's own sources only. JUCE, NAM and other
# third-party code compile into the same targets, so the flags are set per
# source file instead of per target.
include(CheckCXXCompilerFlag)
if(NOT MSVC)
    # Checked with the positive form: compilers accept unknown -Wno- flags quietly.
    check_cxx_compiler_flag(-Wmissing-designated-field-initializers OPENRIG_HAS_WNO_MISSING_DESIGNATED)
endif()

function(openrig_strict_sources)
    if(MSVC)
        # C4324: padding after alignas is what the lock-free queues ask for.
        # C4996: std::getenv is fine here.
        # C4100: unused parameters are allowed on the other compilers too.
        set(flags /W4 /wd4100 /wd4324 /wd4996)
        if(OPENRIG_WERROR)
            list(APPEND flags /WX)
        endif()
    else()
        set(flags -Wall -Wextra -Wshadow -Wnon-virtual-dtor -Wno-unused-parameter)
        if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
            # GCC's -Wshadow also covers members; this
            # makes Clang as strict, so a Mac build catches what Linux would.
            list(APPEND flags -Wshadow-field-in-constructor -Wshadow-field)
            # As MSVC's C4244.
            list(APPEND flags -Wshorten-64-to-32)
        endif()
        # Naming some fields of a struct and leaving the rest at their
        # defaults is the point of designated initialisers.
        if(OPENRIG_HAS_WNO_MISSING_DESIGNATED)
            list(APPEND flags -Wno-missing-designated-field-initializers)
        endif()
        if(OPENRIG_WERROR)
            list(APPEND flags -Werror)
        endif()
    endif()
    foreach(src IN LISTS ARGN)
        set_property(SOURCE "${src}" APPEND PROPERTY COMPILE_OPTIONS ${flags})
    endforeach()
endfunction()
