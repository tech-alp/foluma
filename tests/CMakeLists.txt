find_package(Catch2 3.15.3 EXACT CONFIG REQUIRED)
add_executable(
    foluma_tests
    block_tests.cpp
    native_block_tests.cpp
    document_tests.cpp
    session_tests.cpp
    render_tests.cpp
    plan_map_tests.cpp
    review_tests.cpp
    flow_tests.cpp
    question_tests.cpp)
target_link_libraries(foluma_tests PRIVATE foluma_blocks foluma_plan foluma_flow foluma_question Catch2::Catch2WithMain)
target_compile_definitions(foluma_tests PRIVATE FOLUMA_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
add_test(NAME foluma_headless COMMAND foluma_tests)
add_test(
    NAME foluma_qt_sdk_abi
    COMMAND
        ${CMAKE_COMMAND}
        "-DOVERLAY_MODULE=${PROJECT_SOURCE_DIR}/cmake/QtVcpkgOverlays.cmake"
        "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/qt-sdk-abi"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/toolchain/qt_sdk_abi.cmake")

if(NOT FOLUMA_BUILD_QUICK)
    return()
endif()

find_package(Qt6 6.12 REQUIRED COMPONENTS Test)
add_subdirectory(qt-host)

qt_add_executable(foluma_document_files_tests document_files_tests.cpp)
target_link_libraries(foluma_document_files_tests PRIVATE Foluma::DocumentFiles foluma_markdown Qt6::Gui Qt6::Test)
target_compile_definitions(foluma_document_files_tests PRIVATE FOLUMA_CLI="$<TARGET_FILE:foluma_cli>")
add_dependencies(foluma_document_files_tests foluma_cli)
add_test(NAME foluma_document_files COMMAND foluma_document_files_tests)
set_tests_properties(foluma_document_files PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

if(TARGET foluma_desktop)
    qt_add_executable(foluma_document_files_desktop_tests document_files_desktop_tests.cpp)
    target_link_libraries(
        foluma_document_files_desktop_tests
        PRIVATE
            foluma_desktop_ui
            foluma_desktop_uiplugin
            foluma_plan_quickplugin
            Qt6::Test)
    target_compile_definitions(foluma_document_files_desktop_tests PRIVATE FOLUMA_VISUAL_EXECUTABLE="$<TARGET_FILE:foluma_desktop>")
    add_dependencies(foluma_document_files_desktop_tests foluma_desktop)
    qavsi_icons_add_material_fonts(foluma_document_files_desktop_tests ALL)
    qavsi_icons_add_phosphor_fonts(foluma_document_files_desktop_tests ALL BOLD)
    add_test(NAME foluma_document_files_desktop COMMAND foluma_document_files_desktop_tests)
    set_tests_properties(
        foluma_document_files_desktop
        PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QML_DISABLE_DISK_CACHE=1")
    qt_add_executable(foluma_native_tools_desktop_tests native_tools_desktop_tests.cpp)
    target_link_libraries(
        foluma_native_tools_desktop_tests
        PRIVATE
            foluma_desktop_ui
            foluma_desktop_uiplugin
            foluma_plan_quickplugin
            Qt6::Test)
    qavsi_icons_add_material_fonts(foluma_native_tools_desktop_tests ALL)
    qavsi_icons_add_phosphor_fonts(foluma_native_tools_desktop_tests ALL BOLD)
    add_test(NAME foluma_native_tools_desktop COMMAND foluma_native_tools_desktop_tests)
    set_tests_properties(
        foluma_native_tools_desktop
        PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QML_DISABLE_DISK_CACHE=1")
endif()

if(FOLUMA_BUILD_STORYBOARD)
    set(storyboard_fixture "${PROJECT_SOURCE_DIR}/examples/qraft-storyboard/Launch storyboard.md")
    qt_add_executable(foluma_storyboard_tests storyboard_tests.cpp)
    target_link_libraries(foluma_storyboard_tests PRIVATE foluma_storyboard Qt6::Test)
    target_compile_definitions(foluma_storyboard_tests PRIVATE FOLUMA_STORYBOARD_FIXTURE="${storyboard_fixture}")
    add_test(NAME foluma_storyboard COMMAND foluma_storyboard_tests)
    if(TARGET foluma_desktop)
        qt_add_executable(foluma_storyboard_desktop_tests storyboard_desktop_tests.cpp)
        target_link_libraries(
            foluma_storyboard_desktop_tests
            PRIVATE
                foluma_desktop_ui
                foluma_desktop_uiplugin
                foluma_plan_quickplugin
                foluma_storyboard
                foluma_storyboardplugin
                Qt6::Test)
        target_compile_definitions(foluma_storyboard_desktop_tests PRIVATE FOLUMA_STORYBOARD_FIXTURE="${storyboard_fixture}")
        qavsi_icons_add_material_fonts(foluma_storyboard_desktop_tests ALL)
        qavsi_icons_add_phosphor_fonts(foluma_storyboard_desktop_tests ALL BOLD)
        add_test(
            NAME foluma_storyboard_desktop
            COMMAND
                foluma_storyboard_desktop_tests
                editsPortsAndPersistsInTheActualHost
                timelineDragAndDropPersistsAndRenders
                workspaceModesKeepOneEditorAndHistory
                mixedDocumentsKeepEmbeddedStoryboards)
        set_tests_properties(
            foluma_storyboard_desktop
            PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QML_DISABLE_DISK_CACHE=1")
    endif()
endif()

if(TARGET foluma_link_preview)
    qt_add_executable(foluma_link_preview_tests link_preview_tests.cpp)
    target_link_libraries(foluma_link_preview_tests PRIVATE Foluma::LinkPreview foluma_link_previewplugin Qt6::Test)
    if(TARGET foluma_desktop)
        target_link_libraries(foluma_link_preview_tests PRIVATE foluma_desktop_ui foluma_desktop_uiplugin foluma_plan_quickplugin)
        target_compile_definitions(foluma_link_preview_tests PRIVATE FOLUMA_LINK_PREVIEW_DESKTOP_TEST)
        qavsi_icons_add_material_fonts(foluma_link_preview_tests ALL)
        qavsi_icons_add_phosphor_fonts(foluma_link_preview_tests ALL BOLD)
    endif()
    add_test(NAME foluma_link_preview COMMAND foluma_link_preview_tests)
    set_tests_properties(
        foluma_link_preview
        PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QML_DISABLE_DISK_CACHE=1")
endif()

if(TARGET foluma_project_archive)
    qt_add_executable(foluma_project_archive_tests archive_tests.cpp)
    target_link_libraries(foluma_project_archive_tests PRIVATE Foluma::ProjectArchive QuaZip::QuaZip Qt6::Test)
    target_compile_definitions(foluma_project_archive_tests PRIVATE FOLUMA_CLI="$<TARGET_FILE:foluma_cli>")
    add_dependencies(foluma_project_archive_tests foluma_cli)
    add_test(NAME foluma_project_archive COMMAND foluma_project_archive_tests)
endif()

if(TARGET foluma_spelling)
    qt_add_executable(foluma_spelling_tests spelling_tests.cpp)
    target_link_libraries(foluma_spelling_tests PRIVATE Foluma::Spelling foluma_spellingplugin Qt6::Test)
    target_compile_definitions(foluma_spelling_tests PRIVATE FOLUMA_CLI="$<TARGET_FILE:foluma_cli>")
    add_dependencies(foluma_spelling_tests foluma_cli)
    add_test(NAME foluma_spelling COMMAND foluma_spelling_tests)
endif()

qt_add_executable(foluma_text_tests text_tests.cpp)
target_link_libraries(foluma_text_tests PRIVATE foluma_text_quick foluma_text_quickplugin Qt6::Test)
add_test(NAME foluma_text COMMAND foluma_text_tests)
set_tests_properties(foluma_text PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

# A separate Qt host module proves a custom block needs no Foluma or Plan source edits.
add_subdirectory("${PROJECT_SOURCE_DIR}/examples/editor-gallery/block-extensions" block-extensions)
qt_add_executable(foluma_editor_tests editor_tests.cpp)
target_link_libraries(
    foluma_editor_tests
    PRIVATE
        foluma_example_blocks
        foluma_example_blocksplugin
        foluma_editor_quick
        foluma_editor_quickplugin
        foluma_markdown
        foluma_local_store
        Qt6::Test)
add_test(NAME foluma_editor COMMAND foluma_editor_tests)
set_tests_properties(foluma_editor PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

qt_add_executable(foluma_plan_document_tests plan_document_tests.cpp)
target_link_libraries(foluma_plan_document_tests PRIVATE foluma_plan_quick foluma_plan_quickplugin Qt6::Test)
target_compile_definitions(foluma_plan_document_tests PRIVATE FOLUMA_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
add_test(NAME foluma_plan_document COMMAND foluma_plan_document_tests)
set_tests_properties(foluma_plan_document PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

qt_add_executable(foluma_quick_tests quick_tests.cpp)
target_link_libraries(foluma_quick_tests PRIVATE foluma_plan_tabs foluma_plan_tabsplugin Qt6::Test Qt6::QuickControls2)
target_compile_definitions(foluma_quick_tests PRIVATE FOLUMA_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
add_test(NAME foluma_quick COMMAND foluma_quick_tests)
set_tests_properties(foluma_quick PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

qt_add_executable(foluma_kanban_tests kanban_tests.cpp)
target_link_libraries(foluma_kanban_tests PRIVATE foluma_plan_tabs foluma_plan_tabsplugin foluma_local_store Qt6::Test Qt6::QuickControls2)
target_compile_definitions(foluma_kanban_tests PRIVATE FOLUMA_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
add_test(NAME foluma_kanban COMMAND foluma_kanban_tests)
set_tests_properties(foluma_kanban PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

qt_add_executable(foluma_map_tests plan_map_ui_tests.cpp)
target_link_libraries(foluma_map_tests PRIVATE foluma_plan_tabs foluma_plan_tabsplugin foluma_local_store Qt6::Test Qt6::QuickControls2)
target_compile_definitions(foluma_map_tests PRIVATE FOLUMA_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
add_test(NAME foluma_map_tests COMMAND foluma_map_tests)
set_tests_properties(foluma_map_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QML_DISABLE_DISK_CACHE=1")

qt_add_executable(foluma_storage_tests storage_tests.cpp)
target_link_libraries(foluma_storage_tests PRIVATE foluma_local_store foluma_plan Qt6::Test)
target_compile_definitions(foluma_storage_tests PRIVATE FOLUMA_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
add_test(NAME foluma_storage COMMAND foluma_storage_tests)

qt_add_executable(foluma_host_tests host_tests.cpp)
target_link_libraries(foluma_host_tests PRIVATE foluma_test_host foluma_test_hostplugin Qt6::Test)
target_compile_definitions(foluma_host_tests PRIVATE FOLUMA_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
add_test(NAME foluma_host COMMAND foluma_host_tests)
set_tests_properties(foluma_host PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

qt_add_executable(foluma_review_ui_tests review_ui_tests.cpp)
target_link_libraries(foluma_review_ui_tests PRIVATE foluma_test_host foluma_test_hostplugin Qt6::Test)
target_compile_definitions(foluma_review_ui_tests PRIVATE FOLUMA_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
add_test(NAME foluma_review_ui COMMAND foluma_review_ui_tests)
set_tests_properties(foluma_review_ui PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QML_DISABLE_DISK_CACHE=1")

# CLI: the skill's example must stay a valid plan, and skill links only replace Foluma's own links.
add_test(
    NAME foluma_cli_check
    COMMAND
        foluma_cli
        check
        "${CMAKE_CURRENT_SOURCE_DIR}/../skills/foluma-plan/references/website-relaunch-example.md"
        "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/explicit-plan-views.md"
        "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/note-flow.md"
        "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/questions.md")
add_test(NAME foluma_cli_check_rejects_plain_markdown COMMAND foluma_cli check "${CMAKE_CURRENT_SOURCE_DIR}/../README.md")
set_tests_properties(foluma_cli_check_rejects_plain_markdown PROPERTIES WILL_FAIL TRUE)
set(cli_home "${CMAKE_CURRENT_BINARY_DIR}/cli-home")
set(cli_env ${CMAKE_COMMAND} -E env HOME=${cli_home} --unset=CLAUDE_CONFIG_DIR --unset=CODEX_HOME)
add_test(NAME foluma_cli_home_reset COMMAND ${CMAKE_COMMAND} -E rm -rf "${cli_home}")
add_test(NAME foluma_cli_skills_link COMMAND ${cli_env} $<TARGET_FILE:foluma_cli> skills link --agent claude,codex)
add_test(NAME foluma_cli_skills_status COMMAND ${cli_env} $<TARGET_FILE:foluma_cli> skills status --agent claude,codex)
add_test(NAME foluma_cli_skills_unlink COMMAND ${cli_env} $<TARGET_FILE:foluma_cli> skills unlink --agent claude,codex)
set_tests_properties(foluma_cli_home_reset PROPERTIES FIXTURES_SETUP cli_home_clean)
set_tests_properties(foluma_cli_skills_link PROPERTIES FIXTURES_REQUIRED cli_home_clean FIXTURES_SETUP cli_links)
set_tests_properties(foluma_cli_skills_status PROPERTIES FIXTURES_REQUIRED cli_links)
set_tests_properties(foluma_cli_skills_unlink PROPERTIES FIXTURES_CLEANUP cli_links)

# Exercise the installed executable and its own resources, not the build CLI.
# Absolute destinations cannot be safely redirected into this isolated prefix.
include(GNUInstallDirs)
if(NOT IS_ABSOLUTE "${CMAKE_INSTALL_BINDIR}" AND NOT IS_ABSOLUTE "${CMAKE_INSTALL_DATADIR}")
    add_test(
        NAME foluma_cli_installed
        COMMAND
            ${CMAKE_COMMAND}
            "-DBUILD_DIR=${PROJECT_BINARY_DIR}"
            "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/installed-cli"
            "-DBINDIR=${CMAKE_INSTALL_BINDIR}"
            "-DDATADIR=${CMAKE_INSTALL_DATADIR}"
            "-DCLI_NAME=$<TARGET_FILE_NAME:foluma_cli>"
            "-DCONFIG=$<CONFIG>"
            -P
            "${CMAKE_CURRENT_SOURCE_DIR}/installed_cli.cmake")
endif()

if(TARGET foluma_desktop)
    qt_add_executable(foluma_changeset_agent_tests changeset_agent_tests.cpp)
    target_link_libraries(foluma_changeset_agent_tests PRIVATE foluma_desktop_ui Qt6::Test)
    target_compile_definitions(
        foluma_changeset_agent_tests
        PRIVATE FOLUMA_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures" FOLUMA_CLI="$<TARGET_FILE:foluma_cli>")
    add_dependencies(foluma_changeset_agent_tests foluma_cli)
    add_test(NAME foluma_changeset_agent COMMAND foluma_changeset_agent_tests)

    qt_add_executable(foluma_native_desktop_tests native_desktop_tests.cpp)
    target_link_libraries(foluma_native_desktop_tests PRIVATE foluma_desktop_ui foluma_desktop_uiplugin foluma_plan_quickplugin Qt6::Test)
    qavsi_icons_add_material_fonts(foluma_native_desktop_tests ALL)
    qavsi_icons_add_phosphor_fonts(foluma_native_desktop_tests ALL BOLD)
    add_test(NAME foluma_native_desktop COMMAND foluma_native_desktop_tests)
    set_tests_properties(
        foluma_native_desktop
        PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QML_DISABLE_DISK_CACHE=1")

    qt_add_executable(foluma_desktop_tests desktop_tests.cpp)
    target_link_libraries(foluma_desktop_tests PRIVATE foluma_desktop_ui foluma_desktop_uiplugin foluma_plan_quickplugin Qt6::Test)
    target_compile_definitions(
        foluma_desktop_tests
        PRIVATE FOLUMA_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures" FOLUMA_CLI="$<TARGET_FILE:foluma_cli>")
    add_dependencies(foluma_desktop_tests foluma_cli)
    qavsi_icons_add_material_fonts(foluma_desktop_tests ALL)
    qavsi_icons_add_phosphor_fonts(foluma_desktop_tests ALL BOLD)
    add_test(NAME foluma_desktop COMMAND foluma_desktop_tests)
    add_test(NAME foluma_desktop_smoke COMMAND foluma_desktop --smoke-test "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/release-plan.md")
    # Desktop components that need no controller are tested in QML.
    find_package(Qt6 6.12 REQUIRED COMPONENTS QuickTest)
    qt_add_executable(
        foluma_desktop_qml_tests
        desktop-qml/main.cpp
        desktop-qml/tst_EditorToolbar.qml
        desktop-qml/tst_ConversationSuggestion.qml
        desktop-qml/tst_DesignTokens.qml
        desktop-qml/tst_DesktopButton.qml
        desktop-qml/tst_DesktopGlyph.qml
        desktop-qml/tst_DesktopTool.qml
        desktop-qml/tst_ViewButton.qml
        desktop-qml/tst_CommandPalette.qml
        desktop-qml/tst_LeaveDialog.qml)
    target_link_libraries(foluma_desktop_qml_tests PRIVATE foluma_desktop_ui foluma_desktop_uiplugin foluma_plan_quickplugin Qt6::QuickTest)
    target_compile_definitions(foluma_desktop_qml_tests PRIVATE QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/desktop-qml")
    qavsi_icons_add_material_fonts(foluma_desktop_qml_tests ALL)
    qavsi_icons_add_phosphor_fonts(foluma_desktop_qml_tests ALL BOLD)
    add_test(NAME foluma_desktop_qml COMMAND foluma_desktop_qml_tests)
    set_tests_properties(
        foluma_desktop foluma_desktop_smoke foluma_desktop_qml
        PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QML_DISABLE_DISK_CACHE=1")
endif()
