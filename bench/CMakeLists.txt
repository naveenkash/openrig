set(OPENRIG_BENCH_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/bench_main.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/BenchRigs.cpp")

add_executable(openrig_bench ${OPENRIG_BENCH_SOURCES})
openrig_strict_sources(${OPENRIG_BENCH_SOURCES})
target_include_directories(openrig_bench PRIVATE "${CMAKE_SOURCE_DIR}")
target_link_libraries(openrig_bench PRIVATE openrig_core juce::juce_recommended_config_flags)
target_compile_definitions(openrig_bench PRIVATE
    JUCE_STANDALONE_APPLICATION=1
    JUCE_WEB_BROWSER=0
    OPENRIG_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
if(WIN32)
    target_compile_definitions(openrig_bench PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
