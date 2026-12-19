add_subdirectory(ui)
if(NOT FOLUMA_BUILD_DESKTOP)
    return() # Tests only need the Foluma.Desktop module.
endif()

qt_add_executable(foluma_desktop main.cpp)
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
