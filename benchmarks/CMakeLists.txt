add_executable (EngineBenchmarks
    MusicalTimeBenchmarks.cpp)

target_compile_definitions (EngineBenchmarks PRIVATE
    JUCE_STANDALONE_APPLICATION=1
    JUCE_USE_CURL=0
    JUCE_WEB_BROWSER=0)

target_link_libraries (EngineBenchmarks PRIVATE
    dc::engine
    Catch2::Catch2WithMain
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags)

dc_apply_warnings (EngineBenchmarks)
