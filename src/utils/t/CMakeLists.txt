# testing binary
add_executable(utils_tests
  tests.cpp
  list.cpp
  datetime.cpp
  encode.cpp
  strings.cpp
  sysutils.cpp
  safety.cpp
)

target_link_libraries(utils_tests
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PRIVATE somitests
  PRIVATE somiutils
)

add_test(
  NAME utils_tests
  COMMAND utils_tests
)
