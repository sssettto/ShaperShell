juce_add_plugin(ShaperShell
    COMPANY_NAME "seto"
    PRODUCT_NAME "ShaperShell"
    BUNDLE_ID "com.seto.shapershell"
    PLUGIN_MANUFACTURER_CODE Seto
    PLUGIN_CODE SpSh
    FORMATS AU VST3
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    AU_MAIN_TYPE kAudioUnitType_MusicEffect
    VST3_CATEGORIES Fx
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD TRUE)

target_sources(ShaperShell PRIVATE
    PluginProcessor.cpp
    PluginEditor.cpp)
target_compile_definitions(ShaperShell PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    JUCE_PLUGINHOST_AU=1 JUCE_PLUGINHOST_VST3=1
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(ShaperShell PRIVATE
    shapershell_core shapershell_host
    juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
