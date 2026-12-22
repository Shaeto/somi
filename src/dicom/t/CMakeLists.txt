# testing binary
add_executable(dicom_tests
  echo.cpp
  json.cpp
  path.cpp
  tests.cpp
)

target_link_libraries(dicom_tests
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PRIVATE somitests somidicom somidcmnet
)

target_compile_definitions(dicom_tests PRIVATE SOMI_TEST_PKI_DIR="${CMAKE_SOURCE_DIR}/pki")

add_test(
  NAME dicom_tests
  COMMAND dicom_tests ${CMAKE_CURRENT_SOURCE_DIR}/data
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
