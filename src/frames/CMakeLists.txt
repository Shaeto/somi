add_library(somiframes frames.cpp)

target_include_directories(somiframes PUBLIC include)

target_link_libraries(somiframes
  PUBLIC somiutils somilogger
)
