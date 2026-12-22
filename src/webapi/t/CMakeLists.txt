add_executable(webapi_tests
  tests.cpp
)

target_link_libraries(webapi_tests
  PRIVATE nssomi_options
  PRIVATE somitests somiwebapi
)

add_test(
  NAME webapi_tests
  COMMAND webapi_tests
)
