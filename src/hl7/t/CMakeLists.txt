# testing binary
add_executable(hl7_tests
  tests.cpp
  message.cpp
  ack.cpp
  utils.cpp
  path.cpp
)

target_link_libraries(hl7_tests
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PRIVATE somitests somihl7 somiutils somilogger
  PRIVATE -ldcmdata
)

add_test(
  NAME hl7_tests
  COMMAND hl7_tests ${CMAKE_CURRENT_SOURCE_DIR}/data
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
