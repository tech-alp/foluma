add_library(foluma_core STATIC src/anchor.cpp src/document.cpp src/session.cpp)
add_library(Foluma::Core ALIAS foluma_core)
target_include_directories(foluma_core PUBLIC include)
foluma_enable_warnings(foluma_core)
