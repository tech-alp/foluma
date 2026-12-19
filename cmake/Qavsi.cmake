include(FetchContent)
fetchcontent_declare(
    foluma_qavsi_icons
    GIT_REPOSITORY https://github.com/Qavsi/icons.git
    GIT_TAG 0619b4aa2f72cd7bcf2f450555637a2ec91bf978
    SOURCE_SUBDIR foluma-no-add-subdirectory)
fetchcontent_declare(
    foluma_qavsi_material3
    GIT_REPOSITORY https://github.com/Qavsi/material3.git
    GIT_TAG a38e1b1b499e6af30bc79ea6a54067fca472243b
    SOURCE_SUBDIR foluma-no-add-subdirectory)
fetchcontent_makeavailable(foluma_qavsi_icons foluma_qavsi_material3)
block(PROPAGATE QavsiMaterial3_QML_IMPORT_DIR)
    set(BUILD_SHARED_LIBS ON)
    set(QAVSI_ICONS_BUILD_MATERIAL ON)
    set(QAVSI_ICONS_SOURCE "${foluma_qavsi_icons_SOURCE_DIR}")
    add_subdirectory("${foluma_qavsi_material3_SOURCE_DIR}" qavsi-material3)
endblock()
