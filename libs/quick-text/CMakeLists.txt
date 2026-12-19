qt_add_library(foluma_text_quick STATIC)
qt_add_qml_module(
    foluma_text_quick
    URI
    Foluma.Text
    OUTPUT_DIRECTORY
    ${CMAKE_BINARY_DIR}/qml/Foluma/Text
    SOURCES
    markdown_renderer.hpp
    markdown_renderer.cpp
    source_highlighter.hpp
    source_highlighter.cpp
    QML_FILES
    MarkdownView.qml
    HighlightedSource.qml)
target_include_directories(foluma_text_quick PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(foluma_text_quick PUBLIC Qt6::Quick Qt6::Qml foluma_markdown_render PRIVATE libcmark-gfm_static)
