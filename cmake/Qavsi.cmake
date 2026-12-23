include(FetchContent)
fetchcontent_declare(
    foluma_qavsi_icons
    GIT_REPOSITORY https://github.com/Qavsi/icons.git
    GIT_TAG 39d56833dfc5eb4200620805c3810a843bee8057
    SOURCE_SUBDIR foluma-no-add-subdirectory)
fetchcontent_declare(
    foluma_qavsi_material3
    GIT_REPOSITORY https://github.com/Qavsi/material3.git
    GIT_TAG 48e99b4604125524cee7992f561048c2f44d759d
    SOURCE_SUBDIR foluma-no-add-subdirectory)
fetchcontent_makeavailable(foluma_qavsi_icons foluma_qavsi_material3)
block(PROPAGATE QavsiMaterial3_QML_IMPORT_DIR)
    set(BUILD_SHARED_LIBS ON)
    set(QAVSI_ICONS_BUILD_MATERIAL ON)
    set(QAVSI_ICONS_BUILD_PHOSPHOR ON)
    set(QAVSI_ICONS_SOURCE "${foluma_qavsi_icons_SOURCE_DIR}")
    add_subdirectory("${foluma_qavsi_material3_SOURCE_DIR}" qavsi-material3)
endblock()
