# Test-only host views; kept out of the production Foluma.Desktop module.
qt_add_library(foluma_test_host STATIC)
qt_add_qml_module(
    foluma_test_host
    URI
    Foluma.TestHost
    OUTPUT_DIRECTORY
    ${CMAKE_BINARY_DIR}/qml/Foluma/TestHost
    DEPENDENCIES
    TARGET
    foluma_desktop_ui
    TARGET
    foluma_plan_quick
    TARGET
    foluma_plan_tabs
    QML_FILES
    Main.qml
    PlanMapHeader.qml
    ReviewPanel.qml)
target_link_libraries(
    foluma_test_host
    PUBLIC
        foluma_desktop_ui
        foluma_desktop_uiplugin
        foluma_plan_quickplugin
        foluma_plan_tabs
        foluma_plan_tabsplugin)
