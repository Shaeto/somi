# testing binary
add_executable(base_tests
  tests.cpp
  dataobj.cpp
  deque.cpp
  dsi.cpp
  invocable.cpp
  list.cpp
  lru.cpp
  workers.cpp
)

target_link_libraries(base_tests
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PRIVATE somitests somibase
)

add_test(
  NAME base_tests
  COMMAND base_tests
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
