add_library(somimetrics
  system.cpp
)

target_include_directories(somimetrics
  PUBLIC include
)

target_link_libraries(somimetrics
  PRIVATE nssomi_warnings
)

install (PROGRAMS somistatd DESTINATION sbin)
