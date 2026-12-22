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
    markdown_table_model.hpp
    markdown_table_model.cpp
    live_markdown.hpp
    live_markdown.cpp
    source_highlighter.hpp
    source_highlighter.cpp
    QML_FILES
    MarkdownView.qml
    HighlightedSource.qml)
target_include_directories(foluma_text_quick PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} PRIVATE ${PROJECT_SOURCE_DIR}/libs/markdown/src)
target_link_libraries(
    foluma_text_quick
    PUBLIC Qt6::Quick Qt6::Qml foluma_markdown_render
    PRIVATE libcmark-gfm-extensions_static libcmark-gfm_static)

if(FEATURE_SYNTAX_HIGHLIGHTING)
    target_link_libraries(foluma_text_quick PRIVATE KF6::SyntaxHighlighting)
    target_compile_definitions(foluma_text_quick PUBLIC FOLUMA_WITH_KDE_SYNTAX)
endif()
