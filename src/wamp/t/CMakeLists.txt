# testing binary
add_executable(wamp_tests
  tests.cpp
  serializer.cpp
  hello.cpp
)

target_link_libraries(wamp_tests
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PRIVATE somitests somiwamp
)

add_test(
  NAME wamp_tests
  COMMAND wamp_tests
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
