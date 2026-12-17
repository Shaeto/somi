add_library(somiwebapi
  webapi.cpp
  webstream.cpp
  webdcmstrm.cpp
  webutils.cpp
  server/src/CivetServer.cpp
  server/src/civetweb.c
)

set_source_files_properties(server/src/CivetServer.cpp server/src/civetweb.c PROPERTIES
    SKIP_LINTING TRUE
    COMPILE_OPTIONS "-Wno-useless-cast"
)

target_include_directories(somiwebapi PUBLIC include)
target_include_directories(somiwebapi PRIVATE server/include)

target_compile_definitions(somiwebapi
  PRIVATE NO_FILES=1 NO_SSL=1 SSL_ALREADY_INITIALIZED=1 OPENSSL_API_1_1=1 NO_CACHING=1 USE_ZLIB=1 USE_WEBSOCKET=1 USE_X_DOM_SOCKET=1
)

target_link_libraries(somiwebapi
  PRIVATE nssomi_warnings
  PUBLIC jsoncpp somiutils somibase somiauth
)

add_subdirectory(t)
