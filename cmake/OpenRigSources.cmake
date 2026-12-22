# OpenRig's engine, DSP, preset and processor code. This is an INTERFACE
# library so each consumer (the plugin and the test runner) compiles it with
# its own JUCE module configuration. nam_core is linked whole: its model
# architectures register themselves from static initialisers that a normal
# static link would drop.
file(GLOB_RECURSE OPENRIG_CORE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/src/dsp/*.cpp"
    "${CMAKE_SOURCE_DIR}/src/engine/*.cpp"
    "${CMAKE_SOURCE_DIR}/src/presets/*.cpp"
    "${CMAKE_SOURCE_DIR}/src/gear/*.cpp"
    "${CMAKE_SOURCE_DIR}/src/app/*.cpp"
    "${CMAKE_SOURCE_DIR}/src/recorder/*.cpp"
    "${CMAKE_SOURCE_DIR}/src/plugin/PluginProcessor.cpp"
    "${CMAKE_SOURCE_DIR}/src/plugin/RecorderHost.cpp"
    "${CMAKE_SOURCE_DIR}/src/plugin/Parameters.cpp")

# Factory presets, compiled in so they can't go missing.
file(GLOB OPENRIG_FACTORY_PRESETS CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/assets/presets/factory/*.json")
juce_add_binary_data(OpenRigPresetData
    HEADER_NAME OpenRigPresetData.h
    NAMESPACE OpenRigPresetData
    SOURCES ${OPENRIG_FACTORY_PRESETS})
set_target_properties(OpenRigPresetData PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(openrig_core INTERFACE)
target_sources(openrig_core INTERFACE ${OPENRIG_CORE_SOURCES})
target_include_directories(openrig_core INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_include_directories(openrig_core SYSTEM INTERFACE "${CMAKE_SOURCE_DIR}/external/json/single_include")
# Signalsmith Stretch (MIT) for the recorder's speed and pitch, and the
# Signalsmith Linear FFTs it uses (on Apple, through Accelerate).
target_include_directories(openrig_core SYSTEM INTERFACE
    "${CMAKE_SOURCE_DIR}/external/signalsmith-stretch/include"
    "${CMAKE_SOURCE_DIR}/external/signalsmith-linear/include")
if(APPLE)
    target_compile_definitions(openrig_core INTERFACE SIGNALSMITH_USE_ACCELERATE ACCELERATE_NEW_LAPACK)
    target_link_libraries(openrig_core INTERFACE "-framework Accelerate")
endif()
if(MSVC)
    target_compile_options(openrig_core INTERFACE /bigobj)
endif()
target_link_libraries(openrig_core INTERFACE
    "$<LINK_LIBRARY:WHOLE_ARCHIVE,nam_core>"
    OpenRigPresetData
    juce::juce_audio_utils
    juce::juce_cryptography
    juce::juce_audio_processors
    juce::juce_dsp)
target_compile_definitions(openrig_core INTERFACE
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)
openrig_strict_sources(${OPENRIG_CORE_SOURCES})
