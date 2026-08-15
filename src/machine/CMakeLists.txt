add_library(somimachine
  machine.cpp
  library.cpp
)

target_include_directories(somimachine
  PUBLIC include
)

#target_link_libraries(somimachine
#  PUBLIC somibase somiutils
#)
