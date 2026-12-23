set(flow_schema_file ${CMAKE_CURRENT_SOURCE_DIR}/../schemas/flow-v1.schema.json)
# file(READ) is not tracked by configure_file; reconfigure when the schema changes.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${flow_schema_file})
file(READ ${flow_schema_file} FLOW_SCHEMA)
configure_file(schema.hpp.in generated/flow_schema.hpp @ONLY)

add_library(foluma_flow STATIC flow.cpp)
add_library(Foluma::Flow ALIAS foluma_flow)
target_include_directories(foluma_flow PUBLIC include PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_link_libraries(foluma_flow PUBLIC foluma_markdown PRIVATE nlohmann_json::nlohmann_json nlohmann_json_schema_validator::validator)
foluma_enable_warnings(foluma_flow)
