add_subdirectory(ui)
if(NOT FOLUMA_BUILD_DESKTOP)
    return() # Tests only need the Foluma.Desktop module.
endif()

qt_add_executable(foluma_desktop main.cpp visual_export_worker.cpp visual_export_worker.hpp)
add_dependencies(foluma_desktop foluma_cli)
option(FOLUMA_ENABLE_QML_PREVIEW "Enable QML live preview in Debug desktop builds" OFF)
if(FOLUMA_ENABLE_QML_PREVIEW)
    target_compile_definitions(foluma_desktop PRIVATE $<$<CONFIG:Debug>:QT_QML_DEBUG>)
    # Link-time QML resources need explicit source maps for the preview launcher.
    set(foluma_preview_dir "${CMAKE_CURRENT_BINARY_DIR}/.rcc/qmlpreview")
    set(foluma_preview_rsp "${foluma_preview_dir}/$<CONFIG>/foluma_desktop.rsp")
    file(
        GENERATE
        OUTPUT "${foluma_preview_rsp}"
        CONTENT
            "--resource\n$<JOIN:$<TARGET_PROPERTY:foluma_desktop_ui,_qt_generated_qrc_files>,\n--resource\n>
--resource\n$<JOIN:$<TARGET_PROPERTY:foluma_editor_quick,_qt_generated_qrc_files>,\n--resource\n>
--resource\n$<JOIN:$<TARGET_PROPERTY:foluma_flow_quick,_qt_generated_qrc_files>,\n--resource\n>
--resource\n$<JOIN:$<TARGET_PROPERTY:foluma_kanban_quick,_qt_generated_qrc_files>,\n--resource\n>
--resource\n$<JOIN:$<TARGET_PROPERTY:foluma_question_quick,_qt_generated_qrc_files>,\n--resource\n>
--resource\n$<JOIN:$<TARGET_PROPERTY:foluma_plan_quick,_qt_generated_qrc_files>,\n--resource\n>\n$<TARGET_FILE:foluma_desktop>\n"
        CONDITION "$<CONFIG:Debug>")
    find_program(FOLUMA_QMLPREVIEW_EXECUTABLE NAMES qmlpreview HINTS "${Qt6_DIR}/../../../bin")
    if(FOLUMA_QMLPREVIEW_EXECUTABLE AND CMAKE_BUILD_TYPE STREQUAL "Debug")
        add_custom_target(
            foluma_desktop_qmlpreview
            COMMAND "${FOLUMA_QMLPREVIEW_EXECUTABLE}" --interactive "@${foluma_preview_rsp}"
            DEPENDS foluma_desktop
            USES_TERMINAL
            VERBATIM)
    endif()
endif()
target_link_libraries(foluma_desktop PRIVATE foluma_desktop_ui foluma_desktop_uiplugin foluma_plan_quickplugin)
if(FEATURE_QWINDOWKIT)
    find_package(Qt6 6.12 REQUIRED COMPONENTS CorePrivate GuiPrivate QuickPrivate)
    # QWindowKit looks up QT by alias; reuse the Qt 6 SDK already selected by the application.
    block()
        set(QT_DIR "${Qt6_DIR}")
        find_package(QWindowKit 1.5 CONFIG REQUIRED COMPONENTS Quick)
    endblock()
    target_link_libraries(foluma_desktop PRIVATE QWindowKit::Quick)
    target_compile_definitions(foluma_desktop PRIVATE FOLUMA_WITH_QWINDOWKIT)
endif()
set_target_properties(foluma_desktop PROPERTIES OUTPUT_NAME Foluma)
if(APPLE)
    set_target_properties(
        foluma_desktop
        PROPERTIES
            MACOSX_BUNDLE
            TRUE
            MACOSX_BUNDLE_GUI_IDENTIFIER
            "org.foluma.desktop"
            MACOSX_BUNDLE_BUNDLE_NAME
            "Foluma")
elseif(WIN32)
    set_target_properties(foluma_desktop PROPERTIES WIN32_EXECUTABLE TRUE)
endif()
qavsi_icons_add_material_fonts(foluma_desktop ALL)
qavsi_icons_add_phosphor_fonts(foluma_desktop ALL BOLD)
