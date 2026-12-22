# testing binary
add_executable(properties_tests
  tests.cpp
  certificates.cpp
  cryptokeys.cpp
  entity.cpp
)

target_link_libraries(properties_tests
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PRIVATE somitests
  PRIVATE somiproperties
  PRIVATE ${OPENSSL_LIBRARIES}
)

add_test(
  NAME properties_tests
  COMMAND properties_tests ${CMAKE_CURRENT_SOURCE_DIR}/data
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
