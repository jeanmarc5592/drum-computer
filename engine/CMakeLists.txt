# The engine is an INTERFACE target: its sources are compiled into each consumer (app, tests,
# benchmarks). JUCE modules must be linked PRIVATE into real targets; a static library would
# compile JUCE a second time into the app (see JUCE's "CMake API.md", juce_add_module).
# Only non-GUI modules are allowed here, so GUI code in the engine breaks the test build.
add_library (engine INTERFACE)
add_library (dc::engine ALIAS engine)

target_sources (engine INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/src/bridge/BridgeMessages.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/DrumEngine.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/library/GrooveIndex.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/library/GrooveLibrary.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/library/GrooveText.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/library/MagentaClip.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/library/ShippedGrooves.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/MusicalTime.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/sequencer/Groove.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/sequencer/Metronome.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/sequencer/MidiGrooveReader.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/sequencer/MidiGrooveWriter.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/sequencer/Sequencer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/export/MidiExport.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/export/OfflineRenderer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/export/WavFileWriter.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/mixer/Limiter.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/project/ProjectFile.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/sampler/ComposeKit.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/sampler/Kit.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/sampler/KitLoader.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/sampler/MixerChannels.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/sampler/RegionSelector.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/sampler/SampleFile.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/sampler/Sampler.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/sampler/SoundMath.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/sampler/Voice.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/sfz/KitDescription.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/sfz/SfzParser.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/sfz/SfzPreprocessor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/song/Arrangement.cpp")

target_include_directories (engine INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")

target_link_libraries (engine INTERFACE
    farbot::farbot
    juce::juce_core
    juce::juce_audio_basics
    juce::juce_audio_formats)

# Consumers compile the engine sources, so they need C++20 too.
target_compile_features (engine INTERFACE cxx_std_20)

# Command-line tools that maintain repository content; they use the engine but ship with nothing.
if (DC_BUILD_TOOLS)
    add_subdirectory (tools)
endif()
