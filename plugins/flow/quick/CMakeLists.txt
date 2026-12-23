qt_add_library(foluma_flow_quick STATIC)
qt_add_qml_module(
    foluma_flow_quick
    URI
    Foluma.Flow
    OUTPUT_DIRECTORY
    ${CMAKE_BINARY_DIR}/qml/Foluma/Flow
    DEPENDENCIES
    TARGET
    foluma_editor_quick
    TARGET
    foluma_text_quick
    SOURCES
    flow_map_model.hpp
    flow_map_model.cpp
    QML_FILES
    FlowBlock.qml
    FlowButton.qml
    FlowCard.qml
    FlowLink.qml
    FlowMap.qml
    FlowPalette.qml
    FlowSample.qml
    FlowView.qml)
target_include_directories(foluma_flow_quick PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# A view plugin on the editor; it never links the plan.
target_link_libraries(
    foluma_flow_quick
    PUBLIC
        foluma_flow
        foluma_editor_quick
        foluma_editor_quickplugin
        foluma_text_quick
        foluma_text_quickplugin
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2)
