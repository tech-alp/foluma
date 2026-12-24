qt_add_library(foluma_question_quick STATIC)
qt_add_qml_module(
    foluma_question_quick
    URI
    Foluma.Question
    OUTPUT_DIRECTORY
    ${CMAKE_BINARY_DIR}/qml/Foluma/Question
    DEPENDENCIES
    TARGET
    foluma_editor_quick
    TARGET
    foluma_text_quick
    SOURCES
    question_model.hpp
    question_model.cpp
    QML_FILES
    PathButton.qml
    QuestionBlock.qml
    QuestionOption.qml
    QuestionStage.qml
    QuestionView.qml)
target_include_directories(foluma_question_quick PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# A view plugin on the editor; it never links the plan.
target_link_libraries(
    foluma_question_quick
    PUBLIC
        foluma_question
        foluma_editor_quick
        foluma_editor_quickplugin
        foluma_text_quick
        foluma_text_quickplugin
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2)
