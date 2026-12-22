# testing binary
add_executable(crypto_tests
  tests.cpp
  digest.cpp
  hmac.cpp
  pbkdf2hmacstr.cpp
  sfhash.cpp
  x509.cpp
  evp.cpp
  random.cpp
  crc.cpp
)

target_link_libraries(crypto_tests
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PRIVATE somitests somicrypto
  PRIVATE -ldcmtls
)

add_test(
  NAME crypto_tests
  COMMAND crypto_tests ${CMAKE_CURRENT_SOURCE_DIR}/data
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
