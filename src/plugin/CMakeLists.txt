option(SHAPERSHELL_INSTALL_AFTER_BUILD "Copy plug-ins into the current account after building" ON)

juce_add_plugin(ShaperShell
    COMPANY_NAME "seto"
    PRODUCT_NAME "Unbox"
    # First called ShaperShell. Hosts find saved instances by these codes, so they stay.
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
    COPY_PLUGIN_AFTER_BUILD ${SHAPERSHELL_INSTALL_AFTER_BUILD})

# The plugin's own code, shared with the tests and sbprobe (INTERFACE: compiled per consumer).
add_library(shapershell_plugin_logic INTERFACE)
target_sources(shapershell_plugin_logic INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/PluginProcessor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/PluginEditor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ProxyParameter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/RandomChain.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/SectionView.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/ImportDialog.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/LookAndFeel.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/PresetList.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/BrowserPanel.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/Drawer.cpp)
target_include_directories(shapershell_plugin_logic INTERFACE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(shapershell_plugin_logic INTERFACE shapershell_core shapershell_host juce::juce_audio_utils)

target_compile_definitions(ShaperShell PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    JUCE_PLUGINHOST_AU=1 JUCE_PLUGINHOST_VST3=1
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(ShaperShell PRIVATE
    shapershell_plugin_logic
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
