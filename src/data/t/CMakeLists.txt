# testing binary
add_executable(data_tests container.cpp tests.cpp)

target_link_libraries(data_tests
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PRIVATE somitests somibase somiutils somilogger somidata
)

add_test(
  NAME data_tests
  COMMAND data_tests ${CMAKE_CURRENT_SOURCE_DIR}/data
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
