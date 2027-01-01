qt_add_library(foluma_link_preview STATIC)
qt_add_qml_module(
    foluma_link_preview
    URI
    Foluma.LinkPreview
    OUTPUT_DIRECTORY
    ${CMAKE_BINARY_DIR}/qml/Foluma/LinkPreview
    DEPENDENCIES
    TARGET
    foluma_editor_quick
    SOURCES
    url_attributes.hpp
    url_attributes.cpp
    QML_FILES
    LinkPreviewCard.qml
    LinkPreviewBlock.qml)
add_library(Foluma::LinkPreview ALIAS foluma_link_preview)
target_include_directories(foluma_link_preview PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(foluma_link_preview PUBLIC foluma_editor_quick foluma_editor_quickplugin foluma_markdown Qt6::Network Qt6::Quick)
foluma_enable_warnings(foluma_link_preview)
