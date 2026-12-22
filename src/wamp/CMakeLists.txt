add_library(somiwamp
  client.cpp
  library.cpp
)

target_include_directories(somiwamp PUBLIC include)

target_link_libraries(somiwamp
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PUBLIC somibonefish
  PUBLIC somiautobahn
  PUBLIC sominet
  PUBLIC somilogger
  PUBLIC Boost::thread
  PUBLIC Boost::chrono
)

add_subdirectory(bonefish)
add_subdirectory(autobahn)
add_subdirectory(t)
