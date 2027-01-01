add_executable(foluma_cli main.cpp check.cpp skills.cpp commands.hpp document_files.cpp)
set_target_properties(foluma_cli PROPERTIES OUTPUT_NAME foluma)
target_link_libraries(foluma_cli PRIVATE foluma_agent_bridge foluma_catalog Foluma::DocumentFiles Qt6::Gui)
if(TARGET foluma_spelling)
    target_sources(foluma_cli PRIVATE spell.cpp)
    target_link_libraries(foluma_cli PRIVATE Foluma::Spelling)
    target_compile_definitions(foluma_cli PRIVATE FOLUMA_HAS_SPELLING)
endif()

if(TARGET foluma_project_archive)
    target_sources(foluma_cli PRIVATE archive.cpp)
    target_link_libraries(foluma_cli PRIVATE Foluma::ProjectArchive)
    target_compile_definitions(foluma_cli PRIVATE FOLUMA_HAS_PROJECT_ARCHIVE)
endif()

# The build tree links to source skills, so development edits do not need a reinstall.
cmake_path(SET foluma_skills_source NORMALIZE "${CMAKE_CURRENT_SOURCE_DIR}/../../skills")
cmake_path(SET foluma_skills_build NORMALIZE "${CMAKE_CURRENT_BINARY_DIR}/../share/foluma/skills")
cmake_path(GET foluma_skills_build PARENT_PATH foluma_skills_parent)
file(MAKE_DIRECTORY "${foluma_skills_parent}")
file(CREATE_LINK "${foluma_skills_source}" "${foluma_skills_build}" SYMBOLIC COPY_ON_ERROR)

include(GNUInstallDirs)
if(TARGET foluma_spelling OR TARGET foluma_project_archive)
    # A local install still uses the opt-in shared libraries from the selected prefix.
    set_property(TARGET foluma_cli PROPERTY INSTALL_RPATH_USE_LINK_PATH TRUE)
endif()
set(foluma_skills_install "${CMAKE_INSTALL_DATADIR}/foluma/skills")
# Relative destinations must stay relative to the executable when --prefix changes.
if(IS_ABSOLUTE "${foluma_skills_install}")
    set(foluma_skills_lookup "${CMAKE_INSTALL_FULL_DATADIR}/foluma/skills")
elseif(IS_ABSOLUTE "${CMAKE_INSTALL_BINDIR}")
    message(FATAL_ERROR "Foluma requires an absolute CMAKE_INSTALL_DATADIR with an absolute CMAKE_INSTALL_BINDIR")
else()
    file(RELATIVE_PATH foluma_skills_lookup "/${CMAKE_INSTALL_BINDIR}" "/${foluma_skills_install}")
endif()
target_compile_definitions(
    foluma_cli
    PRIVATE
        "FOLUMA_INSTALLED_SKILLS_DIR=\"${foluma_skills_lookup}\"" "FOLUMA_BUILD_CLI_DIR=\"$<TARGET_FILE_DIR:foluma_cli>\""
        "FOLUMA_BUILD_SKILLS_DIR=\"${foluma_skills_build}\"")
# A local install reuses Qt from the configured SDK. Distribution packaging can
# bundle Qt and set its own relative runtime paths instead.
if(APPLE AND NOT CMAKE_INSTALL_RPATH)
    cmake_path(GET Qt6_DIR PARENT_PATH foluma_qt_cmake_dir)
    cmake_path(GET foluma_qt_cmake_dir PARENT_PATH foluma_qt_lib_dir)
    set_target_properties(foluma_cli PROPERTIES INSTALL_RPATH "${foluma_qt_lib_dir}")
endif()
if(
    UNIX
    AND
    NOT
    CMAKE_INSTALL_RPATH
    AND
    CFORGO_CONFIGURED_PACKAGE_MANAGER
    STREQUAL
    "vcpkg"
    AND
    (TARGET foluma_spelling OR TARGET foluma_project_archive))
    # CMake intentionally excludes build-tree libraries from
    # INSTALL_RPATH_USE_LINK_PATH. A local install reuses this configured
    # vcpkg prefix; a distribution can provide its own CMAKE_INSTALL_RPATH.
    set(vcpkg_runtime_root "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}")
    set(vcpkg_runtime_lib "${vcpkg_runtime_root}/lib")
    if(IS_DIRECTORY "${vcpkg_runtime_root}/debug/lib")
        set(vcpkg_runtime_lib "$<IF:$<CONFIG:Debug>,${vcpkg_runtime_root}/debug/lib,${vcpkg_runtime_lib}>")
    endif()
    set_property(TARGET foluma_cli APPEND PROPERTY INSTALL_RPATH "${vcpkg_runtime_lib}")
endif()
install(TARGETS foluma_cli RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT FolumaAgent)
install(DIRECTORY "${foluma_skills_source}/" DESTINATION "${foluma_skills_install}" COMPONENT FolumaAgent)
