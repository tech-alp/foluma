qt_add_library(foluma_kanban_quick STATIC)
qt_add_qml_module(
    foluma_kanban_quick
    URI
    Foluma.Kanban
    OUTPUT_DIRECTORY
    ${CMAKE_BINARY_DIR}/qml/Foluma/Kanban
    DEPENDENCIES
    TARGET
    foluma_plan_quick
    SOURCES
    kanban_move.hpp
    kanban_move.cpp
    QML_FILES
    KanbanBlock.qml
    KanbanCard.qml
    KanbanCardDrag.qml
    KanbanColumn.qml
    KanbanDragHandle.qml
    KanbanDragLayer.qml
    KanbanDropTarget.qml
    KanbanEmbeddedTaskList.qml
    KanbanIconButton.qml
    KanbanInsertionMarker.qml
    KanbanTaskList.qml
    KanbanToolbar.qml
    KanbanView.qml
    RESOURCES
    icons/check-circle-fill.svg
    icons/circle.svg
    icons/circle-half-fill.svg
    icons/plus.svg
    icons/sliders-horizontal.svg
    icons/trash.svg)
target_include_directories(foluma_kanban_quick PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# A view plugin: it uses the plan model, and the plan never links it.
target_link_libraries(foluma_kanban_quick PUBLIC foluma_plan_quick foluma_plan_quickplugin Qt6::Qml Qt6::Quick)
