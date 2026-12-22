add_library(somiwebapi
  webapi.cpp
  webstream.cpp
  webdcmstrm.cpp
  webutils.cpp
  server/src/CivetServer.cpp
  server/src/civetweb.c
)

set(CIVET_COMPILE_OPTIONS "")
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    list(APPEND CIVET_COMPILE_OPTIONS "-Wno-useless-cast")
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    list(APPEND CIVET_COMPILE_OPTIONS "-Wno-format-nonliteral" "-Wno-cast-align")
endif()

set_source_files_properties(server/src/CivetServer.cpp server/src/civetweb.c PROPERTIES
    SKIP_LINTING TRUE
    COMPILE_OPTIONS "${CIVET_COMPILE_OPTIONS}"
)

target_include_directories(somiwebapi PUBLIC include)
target_include_directories(somiwebapi PRIVATE server/include)

target_compile_definitions(somiwebapi
  PRIVATE NO_FILES=1 NO_SSL=1 SSL_ALREADY_INITIALIZED=1 OPENSSL_API_1_1=1 NO_CACHING=1 USE_ZLIB=1 USE_WEBSOCKET=1 USE_X_DOM_SOCKET=1
)

target_link_libraries(somiwebapi
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PUBLIC jsoncpp somiutils somibase somiauth
)

add_subdirectory(t)
