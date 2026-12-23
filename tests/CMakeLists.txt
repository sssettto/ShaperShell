juce_add_console_app(shapershell_tests PRODUCT_NAME "shapershell_tests")
target_sources(shapershell_tests PRIVATE
    smoke_test.cpp
    overlay_route_test.cpp
    shell_settings_test.cpp
    juce_shutdown.cpp
    state_wrap_test.cpp
    hosted_shaperbox_test.cpp
    state_extract_test.cpp
    state_info_test.cpp
    state_compare_test.cpp
    naming_test.cpp
    bank_library_test.cpp
    importer_test.cpp
    shaperbox_library_test.cpp
    user_lists_test.cpp
    random_picker_test.cpp
    fxp_export_test.cpp
    shell_state_test.cpp
    migration_test.cpp
    processor_test.cpp
    ui_layout_test.cpp
    catalog_test.cpp
    chain_plan_test.cpp
    chain_name_test.cpp
    chain_habits_test.cpp)
target_compile_definitions(shapershell_tests PRIVATE
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_AU=1 JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1
    SHAPERSHELL_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
    SHAPERSHELL_REPO="${CMAKE_SOURCE_DIR}")
target_link_libraries(shapershell_tests PRIVATE
    shapershell_core shapershell_host shapershell_plugin_logic Catch2::Catch2WithMain
    juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
include(${Catch2_SOURCE_DIR}/extras/Catch.cmake)
catch_discover_tests(shapershell_tests DISCOVERY_MODE PRE_TEST)
