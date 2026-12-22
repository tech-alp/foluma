qt_add_library(foluma_plan_quick STATIC)
set(qanava_sources)
set(qanava_qml)
set(qanava_dependencies)
if(FOLUMA_BUILD_QANAVA)
    list(APPEND qanava_sources ../../../quick/plan_qanava.hpp ../../../quick/plan_qanava.cpp)
    list(APPEND qanava_qml PlanMapQanava.qml)
    list(APPEND qanava_dependencies TARGET QuickQanava)
    target_compile_definitions(foluma_plan_quick PUBLIC FOLUMA_WITH_QANAVA)
    target_link_libraries(foluma_plan_quick PUBLIC QuickQanava QuickQanavaplugin)
endif()
qt_add_qml_module(
    foluma_plan_quick
    URI
    Foluma.Plan
    OUTPUT_DIRECTORY
    ${CMAKE_BINARY_DIR}/qml/Foluma/Plan
    DEPENDENCIES
    TARGET
    foluma_editor_quick
    TARGET
    foluma_text_quick
    ${qanava_dependencies}
    SOURCES
    ${qanava_sources}
    ../../../quick/plan_model.hpp
    ../../../quick/plan_model.cpp
    ../../../quick/kanban_move.hpp
    ../../../quick/kanban_move.cpp
    QML_FILES
    ${qanava_qml}
    PlanView.qml
    PlanDocumentView.qml
    PlanViewBlock.qml
    KanbanBlock.qml
    PlanMapBlock.qml
    PlanTaskBlock.qml
    FocusView.qml
    KanbanView.qml
    KanbanColumn.qml
    KanbanCard.qml
    KanbanCardDrag.qml
    KanbanToolbar.qml
    KanbanTaskList.qml
    KanbanEmbeddedTaskList.qml
    KanbanInsertionMarker.qml
    PlanMapPalette.qml
    PlanMapIcon.qml
    PlanMapRelation.qml
    PlanMapButton.qml
    PlanMapCheckBox.qml
    PlanMapNavigation.qml
    PlanMapCard.qml
    PlanMapEdges.qml
    PlanMapViewport.qml
    PlanMapDetails.qml
    PlanMapView.qml
    TaskButton.qml
    KanbanDragLayer.qml
    KanbanDragHandle.qml
    KanbanDropTarget.qml
    RESOURCES
    icons/kanban-add.svg
    icons/kanban-settings.svg)
target_include_directories(foluma_plan_quick PUBLIC ../../../quick)
target_link_libraries(
    foluma_plan_quick
    PUBLIC
        foluma_plan
        foluma_editor_quick
        foluma_editor_quickplugin
        foluma_text_quick
        foluma_text_quickplugin
        Qt6::Qml
        Qt6::Quick)
