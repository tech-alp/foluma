set(desktop_qml_files ExternalLinkDialog.qml)
set(desktop_import_path TARGET foluma_milestone)
if(FOLUMA_BUILD_LINK_PREVIEW)
    list(APPEND desktop_import_path TARGET foluma_link_preview)
endif()
if(FOLUMA_BUILD_DESKTOP)
    include("${PROJECT_SOURCE_DIR}/cmake/Qavsi.cmake")
    include("${PROJECT_SOURCE_DIR}/cmake/Toastify.cmake")
    list(
        APPEND
        desktop_qml_files
        DesktopMain.qml
        DesktopDocument.qml
        DesktopAttachmentCard.qml
        DesktopExportDialog.qml
        DesktopSpellingDialog.qml
        DesktopPackageDialog.qml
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
        DesktopTip.qml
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
        LocalCommentsPopup.qml
        DesktopToasts.qml)
    if(FOLUMA_BUILD_STORYBOARD)
        list(APPEND desktop_qml_files DesktopStoryboardView.qml)
        list(APPEND desktop_import_path TARGET foluma_storyboard)
    endif()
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
    TARGET
    foluma_question_quick
    ${desktop_import_path}
    SOURCES
    comment_book.hpp
    comment_book.cpp
    review_controller.hpp
    review_controller.cpp
    viewer_controller.hpp
    viewer_controller.cpp
    desktop_native_tools.cpp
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
        foluma_question_quick
        foluma_question_quickplugin
        foluma_local_store
        Qt6::QuickControls2
    PRIVATE
        foluma_agent_bridge
        foluma_catalog
        Foluma::DocumentFiles
        foluma_milestone
        foluma_milestoneplugin)

if(FOLUMA_BUILD_LINK_PREVIEW)
    target_link_libraries(foluma_desktop_ui PRIVATE foluma_link_preview foluma_link_previewplugin)
    target_compile_definitions(foluma_desktop_ui PRIVATE FOLUMA_WITH_LINK_PREVIEW)
endif()

if(FOLUMA_BUILD_SPELLING)
    target_link_libraries(foluma_desktop_ui PRIVATE Foluma::Spelling foluma_markdown_render)
    target_compile_definitions(foluma_desktop_ui PRIVATE FOLUMA_WITH_SPELLING)
endif()

if(FOLUMA_BUILD_PROJECT_ARCHIVE)
    target_link_libraries(foluma_desktop_ui PRIVATE Foluma::ProjectArchive)
    target_compile_definitions(foluma_desktop_ui PRIVATE FOLUMA_WITH_PROJECT_ARCHIVE)
endif()

if(FOLUMA_BUILD_STORYBOARD)
    target_link_libraries(foluma_desktop_ui PRIVATE foluma_storyboard foluma_storyboardplugin)
    target_compile_definitions(foluma_desktop_ui PRIVATE FOLUMA_WITH_STORYBOARD)
endif()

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
    # The application engine finds the .qm next to DesktopMain.qml. The source texts are English.
    # English needs its own file too: the engine keeps the last language when the next one has none.
    find_package(Qt6 6.12 REQUIRED COMPONENTS LinguistTools)
    qt_add_translations(
        TARGETS
        foluma_desktop_ui
        SOURCE_TARGETS
        foluma_desktop_ui
        foluma_editor_quick
        foluma_text_quick
        foluma_plan_quick
        foluma_plan_tabs
        foluma_kanban_quick
        foluma_flow_quick
        foluma_question_quick
        foluma_milestone
        TS_FILES
        "${PROJECT_SOURCE_DIR}/translations/qml_tr.ts"
        PLURALS_TS_FILE
        "${PROJECT_SOURCE_DIR}/translations/qml_en.ts"
        RESOURCE_PREFIX
        /qt/qml/Foluma/Desktop/i18n
        LUPDATE_OPTIONS
        -no-obsolete
        -locations
        none)
endif()
