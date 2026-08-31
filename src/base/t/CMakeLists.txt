# testing binary
add_executable(base_tests
  tests.cpp
  crc.cpp
  lru.cpp
  list.cpp
  workers.cpp
  deque.cpp
  dsi.cpp
  invocable.cpp
)

target_link_libraries(base_tests
  PRIVATE somitests somibase
)

add_test(
  NAME base_tests
  COMMAND base_tests
)
