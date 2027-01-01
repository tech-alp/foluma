find_package(KF6Sonnet 6.33 CONFIG REQUIRED)
qt_add_library(foluma_spelling STATIC)
add_library(Foluma::Spelling ALIAS foluma_spelling)
qt_add_qml_module(
    foluma_spelling
    URI
    Foluma.Spelling
    OUTPUT_DIRECTORY
    ${CMAKE_BINARY_DIR}/qml/Foluma/Spelling
    SOURCES
    spelling.hpp
    spelling.cpp
    spellcheck_model.hpp
    spellcheck_model.cpp)
target_include_directories(foluma_spelling PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(foluma_spelling PUBLIC Qt6::Core Qt6::Qml PRIVATE KF6::SonnetCore foluma_markdown_render)
foluma_enable_warnings(foluma_spelling)
