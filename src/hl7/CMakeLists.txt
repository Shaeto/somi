add_library(somihl7
  message.cpp
  path.cpp
  specificcharacterset.cpp
  error.cpp
  ack.cpp
  definition.cpp
  utils.cpp
)

target_include_directories(somihl7 PUBLIC include)
target_link_libraries(somihl7
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PUBLIC jsoncpp
  PUBLIC somilogger
  PUBLIC -ldcmdata
)

add_library(somihl7net mllp.cpp)

target_include_directories(somihl7net
  PUBLIC include
  PRIVATE ${OPENSSL_INCLUDE_DIR}
)

target_link_libraries(somihl7net
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PUBLIC somibase
  PUBLIC somihl7
  PUBLIC jsoncpp
  PUBLIC somiutils
  PUBLIC sominet
  PUBLIC -ldcmnet -ldcmtls
  PRIVATE ${OPENSSL_LIBRARIES}
)

add_subdirectory(t)
