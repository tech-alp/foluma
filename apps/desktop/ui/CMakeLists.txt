set(desktop_qml_files ExternalLinkDialog.qml)
set(desktop_import_path)
if(FOLUMA_BUILD_DESKTOP)
    include("${PROJECT_SOURCE_DIR}/cmake/Qavsi.cmake")
    include("${PROJECT_SOURCE_DIR}/cmake/Toastify.cmake")
    list(
        APPEND
        desktop_qml_files
        DesktopMain.qml
        DesktopDocument.qml
        DesktopNavigation.qml
        DesktopNavigationRow.qml
        searchtext.js
        QuickPlanSwitcher.qml
        CommandPalette.qml
        DesktopSettings.qml
        RaisedCard.qml
        LeaveDialog.qml
        DesktopHeader.qml
        DesktopTheme.qml
        DesktopTool.qml
        DesktopButton.qml
        DesktopFab.qml
        KeyIconButton.qml
        DesktopMenuItem.qml
        MenuRow.qml
        MenuRowContent.qml
        AgentMark.qml
        TaskStatusButton.qml
        TaskHeadingTools.qml
        EditorToolbar.qml
        DesktopGlyph.qml
        ConversationPanel.qml
        ConversationMessage.qml
        ConversationNote.qml
        ConversationQuote.qml
        ConversationSuggestion.qml
        changedwords.js
        AnnotationPopup.qml
        DesktopToasts.qml)
    list(APPEND desktop_import_path TARGET Toastify)
    list(APPEND desktop_import_path IMPORT_PATH "${QavsiMaterial3_QML_IMPORT_DIR}")
endif()

qt_add_library(foluma_desktop_ui STATIC)
qt_add_qml_module(
    foluma_desktop_ui
    URI
    Foluma.Desktop
    OUTPUT_DIRECTORY
    ${CMAKE_BINARY_DIR}/qml/Foluma/Desktop
    IMPORTS
    TARGET
    foluma_editor_quick
    TARGET
    foluma_flow_quick
    TARGET
    foluma_kanban_quick
    TARGET
    foluma_plan_quick
    ${desktop_import_path}
    SOURCES
    review_controller.hpp
    review_controller.cpp
    viewer_controller.hpp
    viewer_controller.cpp
    viewer_engine.hpp
    QML_FILES
    ${desktop_qml_files}
    RESOURCES
    fonts/InterVariable.ttf
    icons/agent.svg)
target_include_directories(foluma_desktop_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(
    foluma_desktop_ui
    PUBLIC
        foluma_plan_quick
        foluma_kanban_quick
        foluma_kanban_quickplugin
        foluma_flow_quick
        foluma_flow_quickplugin
        foluma_local_store
        Qt6::QuickControls2
    PRIVATE foluma_agent_bridge)

if(FOLUMA_BUILD_DESKTOP)
    target_link_libraries(
        foluma_desktop_ui
        PUBLIC
            QavsiMaterial3::Style
            QavsiIcons::Material
            QavsiIcons::Phosphor
            Toastifyplugin
            ToastifyStyleplugin)
    target_compile_definitions(foluma_desktop_ui PUBLIC FOLUMA_DESKTOP_IMPORT_PATH="${QavsiMaterial3_QML_IMPORT_DIR}")
    add_dependencies(foluma_desktop_ui QavsiIconsMaterialPlugin QavsiIconsPhosphorPlugin)
endif()
