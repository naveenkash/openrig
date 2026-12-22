file(GLOB OPENRIG_TEST_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/support/*.cpp")

add_executable(openrig_tests ${OPENRIG_TEST_SOURCES})
openrig_strict_sources(${OPENRIG_TEST_SOURCES})

target_include_directories(openrig_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(openrig_tests PRIVATE
    openrig_core
    Catch2::Catch2WithMain
    juce::juce_recommended_config_flags)
target_compile_definitions(openrig_tests PRIVATE
    JUCE_STANDALONE_APPLICATION=1
    JUCE_WEB_BROWSER=0
    JUCE_MODAL_LOOPS_PERMITTED=1
    OPENRIG_TEST_DATA_DIR="${CMAKE_SOURCE_DIR}/tests/data"
    OPENRIG_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
if(WIN32)
    target_compile_definitions(openrig_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
# The realtime wrapper calls JUCE code that isn't annotated; RealtimeSanitizer
# checks it at runtime, so the compile-time effect analysis is switched off.
target_compile_options(openrig_tests PRIVATE
    $<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wno-function-effects -Wno-unknown-warning-option>)

include("${CMAKE_SOURCE_DIR}/external/Catch2/extras/Catch.cmake")
catch_discover_tests(openrig_tests TEST_SPEC "~[clock]" DISCOVERY_MODE PRE_TEST)
# Tests paced by the wall clock measure something else when the machine is
# busy with seven others, so each runs on its own.
catch_discover_tests(openrig_tests TEST_SPEC "[clock]" DISCOVERY_MODE PRE_TEST PROPERTIES RUN_SERIAL TRUE)

# UI smoke test: the real editor and web view, no audio device.
juce_add_gui_app(openrig_uihost
    PRODUCT_NAME "OpenRig UI Host"
    NEEDS_WEB_BROWSER TRUE
    NEEDS_WEBVIEW2 TRUE)
set(OPENRIG_UIHOST_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/uihost/Main.cpp"
    "${CMAKE_SOURCE_DIR}/src/plugin/PluginEditor.cpp"
    "${CMAKE_SOURCE_DIR}/src/plugin/UiSelfTest.cpp")
target_sources(openrig_uihost PRIVATE ${OPENRIG_UIHOST_SOURCES})
openrig_strict_sources(${OPENRIG_UIHOST_SOURCES})
target_link_libraries(openrig_uihost PRIVATE openrig_core OpenRigUiData juce::juce_gui_extra juce::juce_recommended_config_flags)
target_compile_definitions(openrig_uihost PRIVATE
    JUCE_WEB_BROWSER=1
    JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1
    JUCE_APPLICATION_NAME_STRING="OpenRig UI Host"
    JUCE_APPLICATION_VERSION_STRING="1.0")
if(WIN32)
    target_compile_definitions(openrig_uihost PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

# The offline renderer: a factory preset played by a synthesised DI must
# come out audible and finite, and be written to disk.
add_test(NAME render_demo
         COMMAND openrig_render --preset factory/amber-crunch --demo rock
                 --output "${CMAKE_BINARY_DIR}/tests-output/render_demo.wav")
