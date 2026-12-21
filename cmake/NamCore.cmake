# NeuralAmpModelerCore has no library target of its own, so build its sources
# into a static library here. It does not depend on JUCE.
set(NAM_ROOT "${CMAKE_SOURCE_DIR}/external/NeuralAmpModelerCore")

file(GLOB NAM_SOURCES CONFIGURE_DEPENDS
    "${NAM_ROOT}/NAM/*.cpp"
    "${NAM_ROOT}/NAM/*/*.cpp")

add_library(nam_core STATIC ${NAM_SOURCES})
target_include_directories(nam_core SYSTEM PUBLIC
    "${NAM_ROOT}"
    "${NAM_ROOT}/Dependencies/eigen"
    "${NAM_ROOT}/Dependencies/nlohmann"
    "${NAM_ROOT}/Dependencies/AudioDSPTools")
target_compile_definitions(nam_core PUBLIC NAM_ENABLE_A2_FAST)
target_compile_features(nam_core PUBLIC cxx_std_20)
set_target_properties(nam_core PROPERTIES POSITION_INDEPENDENT_CODE ON FOLDER "external")

if(WIN32)
    target_compile_definitions(nam_core PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
if(MSVC)
    target_compile_options(nam_core PRIVATE /bigobj /W0)
else()
    target_compile_options(nam_core PRIVATE -w)
endif()
# Eigen is much faster with optimisation even in Debug builds.
if(NOT MSVC)
    target_compile_options(nam_core PRIVATE $<$<CONFIG:Debug>:-O2>)
endif()
