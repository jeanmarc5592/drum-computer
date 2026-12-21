# GrooveTool builds the shipped groove library in grooves/ (docs/PLAN_M4.md, "Groove tool").
add_executable (GrooveTool GrooveTool.cpp)

target_compile_definitions (GrooveTool PRIVATE
    JUCE_STANDALONE_APPLICATION=1
    JUCE_USE_CURL=0
    JUCE_WEB_BROWSER=0)

target_link_libraries (GrooveTool PRIVATE
    dc::engine
    juce::juce_cryptography
    juce::juce_recommended_config_flags)

dc_apply_warnings (GrooveTool)
