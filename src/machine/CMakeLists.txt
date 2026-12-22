add_library(somimachine
  machine.cpp
  library.cpp
)

target_include_directories(somimachine
  PUBLIC include
)

target_link_libraries(somimachine
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
)
