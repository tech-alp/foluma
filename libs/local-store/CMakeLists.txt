qt_add_library(foluma_local_store STATIC local_store.cpp local_store.hpp project_paths.hpp)
target_include_directories(foluma_local_store PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(foluma_local_store PUBLIC Qt6::Core)
