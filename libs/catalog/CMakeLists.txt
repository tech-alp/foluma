# Embed trusted, data-only source templates; neither the CLI nor Desktop needs a
# mutable external folder to create a document.
set(template_entries "")
foreach(id IN ITEMS architecture-review implementation-plan api-flow)
    set(dir "${PROJECT_SOURCE_DIR}/templates/${id}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${dir}/template.json" "${dir}/starter.md" "${dir}/SKILL.md")
    file(READ "${dir}/template.json" manifest)
    file(READ "${dir}/starter.md" markdown)
    file(READ "${dir}/SKILL.md" skill)
    foreach(key IN ITEMS id title documentType version)
        string(JSON template_${key} GET "${manifest}" "${key}")
    endforeach()
    if(NOT id STREQUAL template_id)
        message(FATAL_ERROR "Foluma template ID must match its directory: ${id}")
    endif()
    foreach(field IN ITEMS template_title template_documentType markdown skill)
        string(FIND "${${field}}" ")FOLUMATEMPLATE\"" escaped)
        if(NOT escaped EQUAL -1)
            message(FATAL_ERROR "Invalid raw-string terminator in Foluma template: ${id}")
        endif()
    endforeach()
    string(
        CONFIGURE
        [=[
    {"@id@", R"FOLUMATEMPLATE(@template_title@)FOLUMATEMPLATE", R"FOLUMATEMPLATE(@template_documentType@)FOLUMATEMPLATE", @template_version@,
     R"FOLUMATEMPLATE(@markdown@)FOLUMATEMPLATE", R"FOLUMATEMPLATE(@skill@)FOLUMATEMPLATE"},
]=]
        declaration
        @ONLY)
    string(APPEND template_entries "${declaration}")
endforeach()
configure_file(templates.inc.in templates.inc @ONLY)

add_library(foluma_catalog catalog.cpp templates.cpp)
target_include_directories(foluma_catalog PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_include_directories(foluma_catalog PUBLIC include)
target_link_libraries(foluma_catalog PUBLIC foluma_plan foluma_flow foluma_question)
foluma_enable_warnings(foluma_catalog)
