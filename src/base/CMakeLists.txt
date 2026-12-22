add_library(somibase
  global_path.cpp
  dcmstdstrm.cpp
  dataobj.cpp
  dsi.cpp
  intl.cpp
  intldsi.cpp
  worker.cpp
  parallel_worker.cpp
)

target_include_directories(somibase
  PUBLIC include
)

target_link_libraries(somibase
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PUBLIC somiutils somidicom sominet
  PUBLIC -lofstd -ldcmdata
)

add_subdirectory(t)
