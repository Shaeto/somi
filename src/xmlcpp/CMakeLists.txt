add_library(xmlcpp xmlRead.cpp xmlWrite.cpp)
target_include_directories(xmlcpp PUBLIC include ${LIBXML2_INCLUDE_DIRS})
target_link_libraries(xmlcpp
  PRIVATE nssomi_options
  PUBLIC ${LIBXML2_LIBRARIES}
)
