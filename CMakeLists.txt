cmake_minimum_required(VERSION 3.25)

# Before project(), which otherwise fixes it to the version of the Mac that builds.
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS version")

# Windows: Microsoft's C++ runtime goes inside the plugins and the app, because
# not every PC has it installed.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(OpenRig VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

option(OPENRIG_WERROR "Treat warnings in OpenRig sources as errors" ON)
option(OPENRIG_COPY_PLUGINS "Copy built plugins to the user plugin folders" OFF)
option(OPENRIG_RTSAN "Build with RealtimeSanitizer (clang 20+, Linux)" OFF)
option(OPENRIG_ASAN "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(OPENRIG_BUILD_TESTS "Build the unit tests" ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(OpenRigWarnings)

if(OPENRIG_RTSAN)
    add_compile_options(-fsanitize=realtime)
    add_link_options(-fsanitize=realtime)
    add_compile_definitions(OPENRIG_RTSAN=1)
endif()
if(OPENRIG_ASAN)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
    add_compile_definitions(OPENRIG_ASAN=1)
endif()

# Third-party code
add_subdirectory(external/JUCE)
add_subdirectory(external/clap-juce-extensions EXCLUDE_FROM_ALL)
include(NamCore)

# OpenRig code shared by the plugin and the tests
include(OpenRigSources)

add_subdirectory(src)
add_subdirectory(bench)
add_subdirectory(tools/render)

if(OPENRIG_BUILD_TESTS)
    enable_testing()
    add_subdirectory(external/Catch2 EXCLUDE_FROM_ALL)
    add_subdirectory(tests)
endif()
