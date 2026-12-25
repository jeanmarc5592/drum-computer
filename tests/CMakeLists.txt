include (Catch)

add_executable (EngineTests
    engine/bridge/BridgeMessagesTests.cpp
    engine/bridge/LibraryMessagesTests.cpp
    engine/bridge/PadSampleMessagesTests.cpp
    engine/bridge/PatternMessagesTests.cpp
    engine/bridge/ExportMessagesTests.cpp
    engine/bridge/MixerMessagesTests.cpp
    engine/bridge/ProjectMessagesTests.cpp
    engine/bridge/SongMessagesTests.cpp
    engine/bridge/TransportMessagesTests.cpp
    engine/DrumEngineGoldenTests.cpp
    engine/DrumEngineMixerTests.cpp
    engine/DrumEngineSongTests.cpp
    engine/DrumEngineTests.cpp
    engine/DrumEngineTransportTests.cpp
    engine/GmDrumMapTests.cpp
    engine/library/GrooveIndexTests.cpp
    engine/library/GrooveLibraryTests.cpp
    engine/library/GrooveTextTests.cpp
    engine/library/MagentaClipTests.cpp
    engine/library/ShippedLibraryTests.cpp
    engine/library/ShippedGroovesTests.cpp
    engine/FarbotTests.cpp
    engine/MusicalTimeTests.cpp
    engine/sequencer/HumanizeTests.cpp
    engine/sequencer/MetronomeTests.cpp
    engine/sequencer/MidiGrooveReaderTests.cpp
    engine/sequencer/MidiGrooveWriterTests.cpp
    engine/sequencer/SequencerTests.cpp
    engine/export/MidiExportTests.cpp
    engine/export/OfflineRendererTests.cpp
    engine/export/WavFileWriterTests.cpp
    engine/mixer/LimiterTests.cpp
    engine/project/ProjectFileTests.cpp
    engine/sampler/ComposeKitTests.cpp
    engine/sampler/KitLoaderTests.cpp
    engine/sampler/MixerChannelsTests.cpp
    engine/sampler/RegionSelectorTests.cpp
    engine/sampler/SampleFileTests.cpp
    engine/sampler/SamplerGoldenTests.cpp
    engine/sampler/SamplerTests.cpp
    engine/sampler/SoundMathTests.cpp
    engine/sampler/VoiceTests.cpp
    engine/sfz/KitDescriptionTests.cpp
    engine/sfz/SfzParserTests.cpp
    engine/sfz/SfzPreprocessorTests.cpp
    engine/song/ArrangementTests.cpp)

target_compile_definitions (EngineTests PRIVATE
    JUCE_STANDALONE_APPLICATION=1
    JUCE_USE_CURL=0
    JUCE_WEB_BROWSER=0
    DC_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden"
    DC_GROOVES_DIR="${PROJECT_SOURCE_DIR}/grooves")

target_include_directories (EngineTests PRIVATE support)

target_link_libraries (EngineTests PRIVATE
    dc::engine
    Catch2::Catch2WithMain
    juce::juce_recommended_config_flags)

dc_apply_warnings (EngineTests)
dc_apply_sanitizers (EngineTests)

catch_discover_tests (EngineTests)
