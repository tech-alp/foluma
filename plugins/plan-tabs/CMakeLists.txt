# The tabbed PlanView for embedders: it composes the plan with its view plugins.
qt_add_library(foluma_plan_tabs STATIC)
qt_add_qml_module(
    foluma_plan_tabs
    URI
    Foluma.PlanTabs
    OUTPUT_DIRECTORY
    ${CMAKE_BINARY_DIR}/qml/Foluma/PlanTabs
    DEPENDENCIES
    TARGET
    foluma_kanban_quick
    TARGET
    foluma_plan_quick
    TARGET
    foluma_text_quick
    QML_FILES
    PlanView.qml
    PlanMapNavigation.qml)
target_link_libraries(foluma_plan_tabs PUBLIC foluma_kanban_quick foluma_kanban_quickplugin Qt6::Qml Qt6::Quick)
