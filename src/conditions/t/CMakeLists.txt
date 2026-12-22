# testing binary
add_executable(condition_tests conditions.cpp tests.cpp)

target_link_libraries(condition_tests
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PRIVATE somitests somibase somiutils somilogger somiscripting_core somiconditions somidocuments
  PRIVATE -ldcmdata -ldcmxml
  PRIVATE ${OPENSSL_LIBRARIES}
)

add_test(
  NAME condition_tests
  COMMAND condition_tests ${CMAKE_CURRENT_SOURCE_DIR}/data
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
