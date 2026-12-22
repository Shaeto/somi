add_library(somidata
  container.cpp
  error.cpp
  udt.cpp
  sequence.cpp
  keyvalues.cpp keyvalues_pgsql.cpp keyvalues_sqlite.cpp
  pgsql.cpp
)

target_include_directories(somidata
  PUBLIC include
  PRIVATE ${SOMIPQXX_INCLUDE_DIRS}
)

target_link_libraries(somidata
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PUBLIC somibase
  PUBLIC somicrypto
  PUBLIC jsoncpp
  PUBLIC somihl7
  PUBLIC somidocuments
  PUBLIC somirepresentations
  PUBLIC sqlite3x
  PUBLIC ${SOMIPQXX_LIBRARIES} -lpq
)

target_link_options(somidata
  PUBLIC ${SOMIPQXX_LDFLAGS}
)

add_subdirectory(t)
