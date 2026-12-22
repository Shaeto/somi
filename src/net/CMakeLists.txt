add_library(sominet
  net.cpp
  error.cpp
  address.cpp
  session.cpp
  socket.cpp
  connection.cpp
  connection_tcp.cpp
  connection_ssl.cpp
  acceptor.cpp
  sock_acceptor.cpp
  connector.cpp
  sock_connector.cpp
  sock_worker.cpp
  layer_tcp.cpp
  layer_ssl.cpp
  utils.cpp
  statistic.cpp
)

target_include_directories(sominet
  PUBLIC include
  PUBLIC ${OPENSSL_INCLUDE_DIR}
)

target_link_libraries(sominet
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PUBLIC somiutils somibase somicrypto
  PUBLIC ${OPENSSL_LIBRARIES}
  PUBLIC -ldcmnet -ldcmtls
)

add_subdirectory(t)
