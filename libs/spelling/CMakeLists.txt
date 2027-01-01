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
if(CFORGO_CONFIGURED_PACKAGE_MANAGER STREQUAL "vcpkg" AND FEATURE_SPELLING)
    set(sonnet_plugin_root "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/plugins")
    if(NOT IS_DIRECTORY "${sonnet_plugin_root}/kf6/sonnet")
        message(FATAL_ERROR "The Foluma Sonnet package did not install a native spelling provider")
    endif()
    set(sonnet_debug_plugin_root "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/debug/plugins")
    if(IS_DIRECTORY "${sonnet_debug_plugin_root}/kf6/sonnet")
        set(sonnet_plugin_root "$<IF:$<CONFIG:Debug>,${sonnet_debug_plugin_root},${sonnet_plugin_root}>")
    endif()
    # Point the development build at its *consumer's* vcpkg package, not the
    # build-time staging prefix embedded in a cached Sonnet binary.
    target_compile_definitions(foluma_spelling PRIVATE "FOLUMA_SONNET_PLUGIN_ROOT=\"${sonnet_plugin_root}\"")
endif()
