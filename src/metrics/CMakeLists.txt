add_library(somimetrics
  system.cpp
)

target_include_directories(somimetrics
  PUBLIC include
)

install (PROGRAMS somistatd DESTINATION sbin)
