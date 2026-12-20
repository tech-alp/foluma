# All package resolution is performed by the Cforgo vcpkg preset before
# project().
find_package(Cforgo 0.1 CONFIG REQUIRED NO_CMAKE_FIND_ROOT_PATH)
find_package(cmark-gfm CONFIG REQUIRED)
find_package(cmark-gfm-extensions CONFIG REQUIRED)
find_package(nlohmann_json 3.12.0 EXACT CONFIG REQUIRED)
find_package(nlohmann_json_schema_validator 2.4.0 EXACT CONFIG REQUIRED)
