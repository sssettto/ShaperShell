juce_add_console_app(sbprobe PRODUCT_NAME "sbprobe")
target_sources(sbprobe PRIVATE Main.cpp Commands.cpp Probe.cpp)
target_compile_definitions(sbprobe PRIVATE
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    JUCE_PLUGINHOST_AU=1 JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(sbprobe PRIVATE
    shapershell_core shapershell_host shapershell_plugin_logic
    juce::juce_audio_processors juce::juce_audio_utils
    juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
