add_library(somiautobahn INTERFACE)

target_link_libraries(somiautobahn
  INTERFACE Boost::thread
  INTERFACE msgpack-cxx
)

target_include_directories(somiautobahn
  INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include
)
