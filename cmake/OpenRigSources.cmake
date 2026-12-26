# OpenRig's own code: engine, DSP, presets, the app and the processor, compiled
# once. The plugin, the tests, the benchmark and the renderer all link the same
# objects through openrig_core.
#
# JUCE's modules are the exception: each program compiles those itself, because
# they are configured per program (a web browser or not, plugin or app). That is
# safe as long as nothing in this list looks at such a setting: no JucePlugin_*
# and no JUCE_WEB_BROWSER here. Ask at run time instead (AppCore::isStandalone).
#
# nam_core is linked whole: its model architectures register themselves from
# static initialisers that a normal static link would drop.
file(GLOB_RECURSE OPENRIG_CORE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/src/dsp/*.cpp"
    "${CMAKE_SOURCE_DIR}/src/engine/*.cpp"
    "${CMAKE_SOURCE_DIR}/src/presets/*.cpp"
    "${CMAKE_SOURCE_DIR}/src/gear/*.cpp"
    "${CMAKE_SOURCE_DIR}/src/app/*.cpp"
    "${CMAKE_SOURCE_DIR}/src/recorder/*.cpp"
    "${CMAKE_SOURCE_DIR}/src/plugin/PluginProcessor.cpp")

# Factory presets, compiled in so they can't go missing.
file(GLOB OPENRIG_FACTORY_PRESETS CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/assets/presets/factory/*.json")
juce_add_binary_data(OpenRigPresetData
    HEADER_NAME OpenRigPresetData.h
    NAMESPACE OpenRigPresetData
    SOURCES ${OPENRIG_FACTORY_PRESETS})
set_target_properties(OpenRigPresetData PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Dry guitar playing for the tone match to try the amps with (CC BY 4.0,
# THIRD_PARTY_NOTICES.md).
file(GLOB OPENRIG_PLAYING CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/media/audio/di-*.flac")
juce_add_binary_data(OpenRigPlayingData
    HEADER_NAME OpenRigPlayingData.h
    NAMESPACE OpenRigPlayingData
    SOURCES ${OPENRIG_PLAYING})
set_target_properties(OpenRigPlayingData PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(openrig_core INTERFACE)
target_include_directories(openrig_core INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_compile_definitions(openrig_core INTERFACE OPENRIG_VERSION="${PROJECT_VERSION}")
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
if(WIN32)
    target_compile_definitions(openrig_core INTERFACE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
target_link_libraries(openrig_core INTERFACE
    "$<LINK_LIBRARY:WHOLE_ARCHIVE,nam_core>"
    OpenRigPresetData
    OpenRigPlayingData
    juce::juce_audio_utils
    juce::juce_cryptography
    juce::juce_audio_processors
    juce::juce_dsp
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags)
target_compile_definitions(openrig_core INTERFACE
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

# The objects see the headers and settings of what openrig_core links, and none
# of the module sources that come with it.
add_library(openrig_objects OBJECT ${OPENRIG_CORE_SOURCES})
openrig_strict_sources(${OPENRIG_CORE_SOURCES})
add_dependencies(openrig_objects OpenRigPresetData OpenRigPlayingData nam_core)
set_target_properties(openrig_objects PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON)
target_include_directories(openrig_objects PRIVATE $<TARGET_PROPERTY:openrig_core,INTERFACE_INCLUDE_DIRECTORIES>)
target_include_directories(openrig_objects SYSTEM PRIVATE
    $<TARGET_PROPERTY:openrig_core,INTERFACE_SYSTEM_INCLUDE_DIRECTORIES>)
target_compile_definitions(openrig_objects PRIVATE $<TARGET_PROPERTY:openrig_core,INTERFACE_COMPILE_DEFINITIONS>)
target_compile_options(openrig_objects PRIVATE $<TARGET_PROPERTY:openrig_core,INTERFACE_COMPILE_OPTIONS>)
target_sources(openrig_core INTERFACE $<TARGET_OBJECTS:openrig_objects>)
