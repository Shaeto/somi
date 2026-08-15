list(APPEND tables "${SOMI_PROPERTIES_TABLE_LIST}")

foreach(name IN LISTS tables)
list(APPEND mt_args --arg schema=${CMAKE_SOURCE_DIR}/schemas/${name}.json)
list(APPEND data_h_depends ${CMAKE_SOURCE_DIR}/schemas/${name}.json)
endforeach()
list(APPEND mt_args --arg schema=${CMAKE_SOURCE_DIR}/schemas/scalars.json)
list(APPEND data_h_depends ${CMAKE_SOURCE_DIR}/schemas/scalars.json)

add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/openapi.json
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2oapi.pl -o ${CMAKE_CURRENT_BINARY_DIR}/openapi.json ${mt_args}
    ${CMAKE_CURRENT_SOURCE_DIR}/g/template.openapi.json
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2oapi.pl
  DEPENDS ${data_h_depends}
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/template.openapi.json
)

add_custom_target(openapi_properties ALL
  DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/openapi.json
)

install (FILES ${CMAKE_CURRENT_BINARY_DIR}/openapi.json DESTINATION ${SOMI_DATADIR}/openapi/properties/)
