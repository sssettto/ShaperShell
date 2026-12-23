add_library(shapershell_host INTERFACE)
target_sources(shapershell_host INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/StateWrap.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/HostedShaperBox.cpp)
target_include_directories(shapershell_host INTERFACE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(shapershell_host INTERFACE juce::juce_audio_processors juce::juce_graphics juce::juce_gui_basics)
if(APPLE)
    target_sources(shapershell_host INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/NativeOverlay.mm)
    target_link_libraries(shapershell_host INTERFACE
        "-framework CoreFoundation" "-framework QuartzCore" "-framework CoreImage" "-framework AppKit" "-framework CoreAudioKit" "-framework AudioUnit" "-framework AudioToolbox")
else()
    target_sources(shapershell_host INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/NativeOverlay_other.cpp)
endif()
