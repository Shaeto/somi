make_directory( "${CMAKE_CURRENT_BINARY_DIR}/include/somi/auth" )

list(APPEND tables "${SOMI_PROPERTIES_TABLE_LIST}")

foreach(name IN LISTS tables)
list(APPEND mt_args --arg schema=${CMAKE_SOURCE_DIR}/schemas/${name}.json)
list(APPEND data_h_depends ${CMAKE_SOURCE_DIR}/schemas/${name}.json)
endforeach()

list(APPEND mt_args --arg schema=${CMAKE_SOURCE_DIR}/schemas/scalars.json)
list(APPEND data_h_depends ${CMAKE_SOURCE_DIR}/schemas/scalars.json)

add_library(somiauth
  access.cpp error.cpp scopes.cpp
)

target_include_directories(somiauth PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include" "${CMAKE_CURRENT_BINARY_DIR}/include")

add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/include/somi/auth/schemes.h
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl -o ${CMAKE_CURRENT_BINARY_DIR}/include/somi/auth/schemes.h
    ${mt_args} ${CMAKE_CURRENT_SOURCE_DIR}/g/auth_schemes_h.mt
  DEPENDS ${data_h_depends}
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/auth_schemes_h.mt
)
target_sources(somiauth PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/include/somi/auth/schemes.h)

target_link_libraries(somiauth
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PUBLIC jsoncpp somiutils
)

add_subdirectory(t)
