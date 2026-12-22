add_library(somihttp
  client.cpp
)

target_include_directories(somihttp
  PUBLIC include
)

target_link_libraries(somihttp
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PUBLIC sominet
  PUBLIC -lofstd
  PUBLIC Boost::headers
#  PUBLIC Boost::system
)
