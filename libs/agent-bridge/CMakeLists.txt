add_library(foluma_agent_bridge STATIC agent_bridge.cpp)
target_link_libraries(foluma_agent_bridge PUBLIC Qt6::Network)
target_include_directories(foluma_agent_bridge PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
