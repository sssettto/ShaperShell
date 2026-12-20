add_library(shapershell_host INTERFACE)
target_sources(shapershell_host INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/StateWrap.mm
    ${CMAKE_CURRENT_SOURCE_DIR}/HostedShaperBox.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ColourCube.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/EditorRecolour.mm
    ${CMAKE_CURRENT_SOURCE_DIR}/NativeOverlay.mm)
target_include_directories(shapershell_host INTERFACE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(shapershell_host INTERFACE juce::juce_audio_processors juce::juce_graphics juce::juce_gui_basics
    "-framework CoreFoundation" "-framework QuartzCore" "-framework CoreImage" "-framework AppKit" "-framework CoreAudioKit" "-framework AudioUnit" "-framework AudioToolbox")
