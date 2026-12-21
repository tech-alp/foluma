add_executable(foluma_cli main.cpp check.cpp skills.cpp commands.hpp)
set_target_properties(foluma_cli PROPERTIES OUTPUT_NAME foluma)
target_link_libraries(foluma_cli PRIVATE foluma_agent_bridge foluma_plan)

# The CLI finds its skills at <exe dir>/../share/foluma/skills. The build tree mirrors that layout with a
# link to the source skills, so skill edits reach linked agents without a reinstall.
cmake_path(SET foluma_skills_source NORMALIZE "${CMAKE_CURRENT_SOURCE_DIR}/../../skills")
cmake_path(SET foluma_skills_build NORMALIZE "${CMAKE_CURRENT_BINARY_DIR}/../share/foluma/skills")
cmake_path(GET foluma_skills_build PARENT_PATH foluma_skills_parent)
file(MAKE_DIRECTORY "${foluma_skills_parent}")
file(CREATE_LINK "${foluma_skills_source}" "${foluma_skills_build}" SYMBOLIC COPY_ON_ERROR)

include(GNUInstallDirs)
install(TARGETS foluma_cli RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY "${foluma_skills_source}/" DESTINATION ${CMAKE_INSTALL_DATADIR}/foluma/skills)
