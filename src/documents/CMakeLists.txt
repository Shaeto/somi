add_library(somidocuments
  storage.cpp
  registry.cpp
  pgsql_storage.cpp
  cached_registry.cpp
  json_storage.cpp
  content_type.cpp
  urn.cpp
  json_data.cpp
)

target_include_directories(somidocuments
  PUBLIC include
  PUBLIC ${SOMIPQXX_INCLUDE_DIRS}
)

target_link_libraries(somidocuments
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PUBLIC jsoncpp
  PUBLIC somiutils
  PUBLIC somibase
  PUBLIC somidata
  PUBLIC ${SOMIPQXX_LIBRARIES}
)

target_link_options(somidocuments
  PUBLIC ${SOMIPQXX_LDFLAGS}
)
