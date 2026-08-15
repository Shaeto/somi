add_library(somitests
  tests.cpp
)

target_include_directories(somitests
  PUBLIC include
)

target_link_libraries(somitests
  PUBLIC -loflog -lofstd
)
