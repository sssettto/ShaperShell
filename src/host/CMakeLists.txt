add_library(shapershell_host INTERFACE)
target_sources(shapershell_host INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/StateWrap.mm)
target_include_directories(shapershell_host INTERFACE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(shapershell_host INTERFACE juce::juce_audio_processors "-framework CoreFoundation")
