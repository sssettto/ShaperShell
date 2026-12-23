# Core logic shared by the plugin, sbprobe and the tests.
# An INTERFACE library: each consumer compiles these sources together with
# its own copy of the JUCE modules, which avoids duplicate JUCE symbols.
add_library(shapershell_core INTERFACE)
target_sources(shapershell_core INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/Version.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/StateExtract.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/StateInfo.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Naming.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/BankLibrary.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Importer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ShaperBoxLibrary.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/UserLists.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ShellSettings.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/RandomPicker.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/FxpExport.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ShaperShellState.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Migration.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Catalog.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ChainPlan.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ChainName.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ChainHabits.cpp)
target_include_directories(shapershell_core INTERFACE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(shapershell_core INTERFACE
    juce::juce_core juce::juce_data_structures juce::juce_cryptography)
if(APPLE)
    target_link_libraries(shapershell_core INTERFACE z sqlite3 "-framework CoreFoundation")
else()
    find_package(ZLIB REQUIRED)
    find_package(unofficial-sqlite3 CONFIG REQUIRED)   # from vcpkg
    target_link_libraries(shapershell_core INTERFACE ZLIB::ZLIB unofficial::sqlite3::sqlite3 Normaliz)
endif()
