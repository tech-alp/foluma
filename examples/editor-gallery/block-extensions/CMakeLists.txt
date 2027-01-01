qt_add_library(foluma_example_blocks STATIC)
qt_add_qml_module(
    foluma_example_blocks
    URI
    Foluma.Examples.Blocks
    OUTPUT_DIRECTORY
    ${CMAKE_BINARY_DIR}/qml/Foluma/Examples/Blocks
    DEPENDENCIES
    TARGET
    foluma_editor_quick
    TARGET
    foluma_milestone
    QML_FILES
    MilestoneDocument.qml)
target_include_directories(foluma_example_blocks INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(foluma_example_blocks PUBLIC foluma_editor_quick foluma_editor_quickplugin foluma_milestone foluma_milestoneplugin)
