juce_add_gui_app (DrumComputer
    PRODUCT_NAME "Drum Computer"
    COMPANY_NAME "Drum Computer Contributors"
    BUNDLE_ID "io.github.jeanmarc5592.drumcomputer"
    NEEDS_WEB_BROWSER TRUE
    NEEDS_WEBVIEW2 TRUE
    MICROPHONE_PERMISSION_ENABLED FALSE)

target_sources (DrumComputer PRIVATE
    src/AppSettings.cpp
    src/AudioHost.cpp
    src/BackgroundKitLoader.cpp
    src/BackgroundSampleLoader.cpp
    src/ExportJob.cpp
    src/Main.cpp
    src/MainComponent.cpp
    src/MainComponentPads.cpp
    src/MainComponentProjects.cpp
    src/ProjectMenu.cpp
    src/ShippedGrooveData.cpp
    src/WebUi.cpp)

# The shipped groove library (docs/PLAN_M4.md), embedded in every build type. GrooveTool and
# tests/engine/library/ShippedLibraryTests.cpp keep these files in step with their sources.
# The data source is written at configure time, so clang-tidy can check the app without a build.
include ("${PROJECT_SOURCE_DIR}/cmake/EmbedFiles.cmake")
file (GLOB DC_GROOVE_FILES CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/grooves/midi/*.mid")

dc_embed_files (DrumComputerGrooves
    BASE_DIR "${PROJECT_SOURCE_DIR}/grooves"
    HEADER ShippedGrooveFiles.h
    FUNCTION shippedGrooveFiles
    NAMESPACE dc::app
    FILES "${PROJECT_SOURCE_DIR}/grooves/library.json" ${DC_GROOVE_FILES})

target_include_directories (DrumComputerGrooves PRIVATE src)
target_link_libraries (DrumComputer PRIVATE DrumComputerGrooves)

# Debug builds load the Vite dev server (pnpm dev). Other builds embed ui/dist.
set (DC_UI_DIST_DIR "${PROJECT_SOURCE_DIR}/ui/dist")

if (CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_definitions (DrumComputer PRIVATE DC_UI_DEV_SERVER=1)
else()
    file (GLOB_RECURSE DC_UI_FILES CONFIGURE_DEPENDS "${DC_UI_DIST_DIR}/*")

    if (NOT DC_UI_FILES)
        message (FATAL_ERROR "No UI build found in ${DC_UI_DIST_DIR}. Run 'pnpm --dir ui build' first.")
    endif()

    juce_add_binary_data (DrumComputerUi
        HEADER_NAME UiBinaryData.h
        NAMESPACE UiBinaryData
        SOURCES ${DC_UI_FILES})

    target_link_libraries (DrumComputer PRIVATE DrumComputerUi)
    target_compile_definitions (DrumComputer PRIVATE DC_UI_DEV_SERVER=0)
endif()

target_compile_definitions (DrumComputer PRIVATE
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:DrumComputer,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:DrumComputer,JUCE_VERSION>"
    JUCE_USE_CURL=0
    JUCE_WEB_BROWSER=1
    JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1)

target_link_libraries (DrumComputer PRIVATE
    dc::engine
    juce::juce_audio_utils
    juce::juce_gui_extra
    juce::juce_recommended_config_flags)

if (DC_ENABLE_LTO)
    target_link_libraries (DrumComputer PRIVATE juce::juce_recommended_lto_flags)
endif()

dc_apply_warnings (DrumComputer)
dc_apply_sanitizers (DrumComputer)
