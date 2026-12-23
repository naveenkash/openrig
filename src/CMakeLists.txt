set(OPENRIG_PLUGIN_FORMATS AU VST3 Standalone)

juce_add_plugin(OpenRig
    PRODUCT_NAME "OpenRig"
    COMPANY_NAME "OpenRig"
    COMPANY_WEBSITE "https://github.com/naveenkash/openrig"
    BUNDLE_ID "org.openrig.openrig"
    PLUGIN_MANUFACTURER_CODE Opnr
    PLUGIN_CODE Orig
    DESCRIPTION "Open-source guitar and bass amp and effects rig"
    ICON_BIG "${CMAKE_SOURCE_DIR}/packaging/icon/openrig-1024.png"
    ICON_SMALL "${CMAKE_SOURCE_DIR}/packaging/icon/openrig-256.png"
    FORMATS ${OPENRIG_PLUGIN_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    NEEDS_WEB_BROWSER TRUE
    NEEDS_WEBVIEW2 TRUE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "OpenRig needs audio input to process your guitar or bass."
    AU_MAIN_TYPE kAudioUnitType_MusicEffect
    VST3_CATEGORIES Fx Distortion
    COPY_PLUGIN_AFTER_BUILD ${OPENRIG_COPY_PLUGINS})

clap_juce_extensions_plugin(TARGET OpenRig
    CLAP_ID "org.openrig.openrig"
    CLAP_FEATURES audio-effect distortion stereo mono)

set(OPENRIG_PLUGIN_ONLY_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/plugin/PluginEntry.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/plugin/PluginEditor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/plugin/UiSelfTest.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/plugin/UiSelfTestBar.cpp")
target_sources(OpenRig PRIVATE ${OPENRIG_PLUGIN_ONLY_SOURCES})
openrig_strict_sources(${OPENRIG_PLUGIN_ONLY_SOURCES})

target_link_libraries(OpenRig
    PRIVATE
        openrig_core
    PUBLIC # the format wrappers compile with these too
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)

target_compile_definitions(OpenRig PUBLIC
    JUCE_WEB_BROWSER=1
    JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1)


# ---- React UI -------------------------------------------------------------
# Vite builds src/ui/ into a single self-contained index.html, which is compiled
# into the plugin and served to the web view from memory.
set(OPENRIG_UI_DIR "${CMAKE_SOURCE_DIR}/src/ui")
set(OPENRIG_UI_OUT_DIR "${CMAKE_BINARY_DIR}/ui")
set(OPENRIG_UI_HTML "${OPENRIG_UI_OUT_DIR}/index.html")
find_program(OPENRIG_NPM NAMES npm.cmd npm)
file(GLOB_RECURSE OPENRIG_UI_SOURCES CONFIGURE_DEPENDS "${OPENRIG_UI_DIR}/src/*")
list(APPEND OPENRIG_UI_SOURCES
    "${OPENRIG_UI_DIR}/index.html"
    "${OPENRIG_UI_DIR}/vite.config.ts"
    "${OPENRIG_UI_DIR}/tsconfig.json"
    "${CMAKE_SOURCE_DIR}/tsconfig.base.json"
    "${OPENRIG_UI_DIR}/package.json")

if(OPENRIG_NPM)
    # One npm workspace for the whole repo, installed at its root.
    set(OPENRIG_UI_STAMP "${CMAKE_SOURCE_DIR}/node_modules/.package-lock.json")
    add_custom_command(OUTPUT "${OPENRIG_UI_STAMP}"
        COMMAND "${OPENRIG_NPM}" ci --no-audit --no-fund
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        DEPENDS "${CMAKE_SOURCE_DIR}/package-lock.json"
        COMMENT "Installing UI dependencies"
        VERBATIM)
    add_custom_command(OUTPUT "${OPENRIG_UI_HTML}"
        COMMAND "${OPENRIG_NPM}" run build -- --outDir "${OPENRIG_UI_OUT_DIR}" --emptyOutDir
        WORKING_DIRECTORY "${OPENRIG_UI_DIR}"
        DEPENDS ${OPENRIG_UI_SOURCES} "${OPENRIG_UI_STAMP}"
        COMMENT "Building the UI"
        VERBATIM)
else()
    message(WARNING "npm was not found, so the plugin shows a placeholder instead of the UI. Install Node 22.12+.")
    file(WRITE "${OPENRIG_UI_HTML}"
        "<!doctype html><body style='background:#111;color:#ddd;font:16px sans-serif;padding:40px'>"
        "OpenRig was built without its UI (npm not found).</body>")
endif()

juce_add_binary_data(OpenRigUiData
    HEADER_NAME OpenRigUiData.h
    NAMESPACE OpenRigUiData
    SOURCES "${OPENRIG_UI_HTML}")

# The pictures of the gear (tools/gearart) are served beside the page, not
# inlined in it, so the web view decodes only the ones on screen. A target of
# their own: changing the interface doesn't compile them again.
file(GLOB OPENRIG_ART CONFIGURE_DEPENDS "${OPENRIG_UI_DIR}/public/art/*.webp")
juce_add_binary_data(OpenRigArtData
    HEADER_NAME OpenRigArtData.h
    NAMESPACE OpenRigArtData
    SOURCES ${OPENRIG_ART})
target_link_libraries(OpenRig PRIVATE OpenRigUiData OpenRigArtData)
