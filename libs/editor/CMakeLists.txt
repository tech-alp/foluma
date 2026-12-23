qt_add_library(foluma_editor_quick STATIC)
qt_add_qml_module(
    foluma_editor_quick
    URI
    Foluma.Editor
    OUTPUT_DIRECTORY
    ${CMAKE_BINARY_DIR}/qml/Foluma/Editor
    DEPENDENCIES
    TARGET
    foluma_text_quick
    SOURCES
    document_session.hpp
    document_session.cpp
    document_blocks.hpp
    document_blocks.cpp
    block_sweep.hpp
    block_sweep.cpp
    QML_FILES
    DocumentView.qml
    ListMarker.qml
    ViewBlock.qml
    ViewButton.qml
    ViewTheme.qml
    DocumentBlock.qml
    TableAdd.qml
    DocumentTable.qml)
target_include_directories(foluma_editor_quick PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# No plugin target here: the link graph keeps the editor free of plan code.
target_link_libraries(foluma_editor_quick PUBLIC foluma_core foluma_text_quick foluma_text_quickplugin Qt6::Qml Qt6::Quick)
