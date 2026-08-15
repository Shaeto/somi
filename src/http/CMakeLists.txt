add_library(somihttp
  client.cpp
)

target_include_directories(somihttp
  PUBLIC include
)

target_link_libraries(somihttp
  PUBLIC sominet
  PUBLIC -lofstd
  PUBLIC Boost::headers
#  PUBLIC Boost::system
)
