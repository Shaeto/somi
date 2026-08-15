add_executable(auth_tests
  scope.cpp
  tests.cpp
)

target_link_libraries(auth_tests PRIVATE somitests somiauth)

add_test(
  NAME auth_tests
  COMMAND auth_tests
)
