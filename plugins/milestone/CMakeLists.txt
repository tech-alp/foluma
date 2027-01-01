qt_add_library(foluma_milestone STATIC)
qt_add_qml_module(
    foluma_milestone
    URI
    Foluma.Milestone
    OUTPUT_DIRECTORY
    ${CMAKE_BINARY_DIR}/qml/Foluma/Milestone
    DEPENDENCIES
    TARGET
    foluma_editor_quick
    QML_FILES
    MilestoneBlock.qml)
add_library(Foluma::Milestone ALIAS foluma_milestone)
target_include_directories(foluma_milestone PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(foluma_milestone PUBLIC foluma_blocks foluma_markdown foluma_editor_quick foluma_editor_quickplugin)
