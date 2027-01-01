add_library(foluma_graph STATIC graph.cpp)
target_include_directories(foluma_graph PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(foluma_graph PUBLIC Qt6::Core)
foluma_enable_warnings(foluma_graph)
