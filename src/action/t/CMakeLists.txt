# testing binary
add_executable(action_tests scenarios.cpp tests.cpp)

target_link_libraries(action_tests
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PRIVATE somitests somibase somiutils somilogger somiscripting_core somiaction somidocuments
  PRIVATE -ldcmdata -ldcmxml
  PRIVATE ${OPENSSL_LIBRARIES}
)

add_test(
  NAME action_tests
  COMMAND action_tests ${CMAKE_CURRENT_SOURCE_DIR}/data
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
