add_library(somiutils
  list.cpp fsutils.cpp itoa.cpp schedule.cpp strutil.cpp sysutils.cpp utils.cpp
  urlstring.cpp decode.cpp encode.cpp
  libzippp.cpp
  streaming_zip.cpp
)

target_include_directories(somiutils
  PUBLIC include
)

target_link_libraries(somiutils
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PUBLIC somicrypto
  PUBLIC -luuid -lofstd
)

add_subdirectory(t)
