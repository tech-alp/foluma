add_library(foluma_markdown_render STATIC src/render.cpp)
add_library(Foluma::MarkdownRender ALIAS foluma_markdown_render)
target_include_directories(foluma_markdown_render PUBLIC include)
target_link_libraries(foluma_markdown_render PRIVATE libcmark-gfm-extensions_static libcmark-gfm_static)
foluma_enable_warnings(foluma_markdown_render)

add_library(foluma_markdown STATIC src/markdown.cpp)
add_library(Foluma::Markdown ALIAS foluma_markdown)
target_include_directories(foluma_markdown PUBLIC include)
target_link_libraries(
    foluma_markdown
    PUBLIC foluma_core foluma_markdown_render
    PRIVATE libcmark-gfm-extensions_static libcmark-gfm_static nlohmann_json::nlohmann_json)
foluma_enable_warnings(foluma_markdown)
