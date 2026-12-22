# testing binary
add_executable(net_tests
  address.cpp
  acceptor.cpp
  acceptman.cpp
  service.cpp
  hello.cpp
  utils.cpp
#  srv.cpp # - это отладочное приложение, не тест
  tests.cpp
)

target_include_directories(net_tests PRIVATE ${OPENSSL_INCLUDE_DIR})

target_link_libraries(net_tests
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PRIVATE somitests somibase somiutils somicrypto sominet
  PRIVATE -ldcmdata
)

target_compile_definitions(net_tests PRIVATE SOMI_TEST_PKI_DIR="${CMAKE_SOURCE_DIR}/pki")

add_test(
  NAME net_tests
  COMMAND net_tests
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
