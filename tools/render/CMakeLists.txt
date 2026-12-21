# openrig_render: offline rendering of a DI through a preset (and the
# demo clips in media/audio, via scripts/make-demos.sh).
set(OPENRIG_RENDER_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/Main.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/DemoDi.cpp")

add_executable(openrig_render ${OPENRIG_RENDER_SOURCES})
openrig_strict_sources(${OPENRIG_RENDER_SOURCES})
target_link_libraries(openrig_render PRIVATE openrig_core juce::juce_audio_formats juce::juce_recommended_config_flags)
target_compile_definitions(openrig_render PRIVATE
    JUCE_STANDALONE_APPLICATION=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_FLAC=1
    JUCE_USE_OGGVORBIS=1)
if(WIN32)
    target_compile_definitions(openrig_render PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
