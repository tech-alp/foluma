set(plan_schema_file ${CMAKE_CURRENT_SOURCE_DIR}/../schemas/plan-v1.schema.json)
# file(READ) is not tracked by configure_file; reconfigure when the schema changes.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${plan_schema_file})
file(READ ${plan_schema_file} PLAN_SCHEMA)
configure_file(schema.hpp.in generated/plan_schema.hpp @ONLY)

add_library(foluma_plan STATIC plan.cpp review.cpp)
add_library(Foluma::Plan ALIAS foluma_plan)
target_include_directories(
    foluma_plan
    PUBLIC include
    PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_link_libraries(
    foluma_plan
    PUBLIC foluma_markdown
    PRIVATE nlohmann_json::nlohmann_json nlohmann_json_schema_validator::validator)
foluma_enable_warnings(foluma_plan)
