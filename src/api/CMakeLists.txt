make_directory( "${CMAKE_CURRENT_BINARY_DIR}/include/somi/api" )

list(APPEND tables "${SOMI_PROPERTIES_TABLE_LIST}")

add_library(somiapi
  man.cpp
  rs.cpp
  delow.cpp
  qido.cpp
  hl7.cpp
  sendow.cpp
  stow.cpp
  wado.cpp
  ups.cpp
  scripting.cpp
  oauthtoken.cpp
  oauthrevoke.cpp
  openiduserinfo.cpp
  jwks.cpp
  wellknown.cpp
  utils.cpp
)

foreach(name IN LISTS tables)
string(TOLOWER "${name}.h" header_name)
add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/include/somi/api/${header_name}
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl -o ${CMAKE_CURRENT_BINARY_DIR}/include/somi/api/${header_name}
    --arg schema=${CMAKE_SOURCE_DIR}/schemas/${name}.json ${CMAKE_CURRENT_SOURCE_DIR}/g/api_property_table_h.mt
  DEPENDS ${CMAKE_SOURCE_DIR}/schemas/${name}.json
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/api_property_table_h.mt
)
target_sources(somiapi PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/include/somi/api/${header_name})

string(TOLOWER "${name}.cpp" cpp_name)
add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/${cpp_name}
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl -o ${CMAKE_CURRENT_BINARY_DIR}/${cpp_name}
    --arg schema=${CMAKE_SOURCE_DIR}/schemas/${name}.json ${CMAKE_CURRENT_SOURCE_DIR}/g/api_property_table_cpp.mt
  DEPENDS ${CMAKE_SOURCE_DIR}/schemas/${name}.json
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/api_property_table_cpp.mt
)
target_sources(somiapi PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/${cpp_name})
endforeach()

foreach(name IN LISTS tables)
list(APPEND mt_args --arg schema=${CMAKE_SOURCE_DIR}/schemas/${name}.json)
list(APPEND api_properties_depends ${CMAKE_SOURCE_DIR}/schemas/${name}.json)
endforeach()

list(APPEND mt_args --arg schema=${CMAKE_SOURCE_DIR}/schemas/scalars.json)
list(APPEND api_properties_depends ${CMAKE_SOURCE_DIR}/schemas/scalars.json)

add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/include/somi/api/properties.h
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl -o ${CMAKE_CURRENT_BINARY_DIR}/include/somi/api/properties.h
    ${mt_args} ${CMAKE_CURRENT_SOURCE_DIR}/g/api_properties_h.mt
  DEPENDS ${api_properties_depends}
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/api_properties_h.mt
)
target_sources(somiapi PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/include/somi/api/properties.h)

add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/properties.cpp
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl -o ${CMAKE_CURRENT_BINARY_DIR}/properties.cpp
    ${mt_args} ${CMAKE_CURRENT_SOURCE_DIR}/g/api_properties_cpp.mt
  DEPENDS ${api_properties_depends}
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/api_properties_cpp.mt
)
target_sources(somiapi PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/properties.cpp)

add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/include/somi/api/scalars.h
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl -o ${CMAKE_CURRENT_BINARY_DIR}/include/somi/api/scalars.h
    --arg schema=${CMAKE_SOURCE_DIR}/schemas/scalars.json ${CMAKE_CURRENT_SOURCE_DIR}/g/api_property_scalars_h.mt
  DEPENDS ${CMAKE_SOURCE_DIR}/schemas/scalars.json
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/api_property_scalars_h.mt
)
target_sources(somiapi PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/include/somi/api/scalars.h)

add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/scalars.cpp
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl -o ${CMAKE_CURRENT_BINARY_DIR}/scalars.cpp
    --arg schema=${CMAKE_SOURCE_DIR}/schemas/scalars.json ${CMAKE_CURRENT_SOURCE_DIR}/g/api_property_scalars_cpp.mt
  DEPENDS ${CMAKE_SOURCE_DIR}/schemas/scalars.json
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/api_property_scalars_cpp.mt
)
target_sources(somiapi PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/scalars.cpp)

target_include_directories(somiapi PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include" "${CMAKE_CURRENT_BINARY_DIR}/include")

target_link_libraries(somiapi
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PUBLIC jsoncpp
  PUBLIC xmlcpp
  PUBLIC somiauth
  PUBLIC sominet
  PUBLIC somiproperties
  PUBLIC somiwebapi
  PUBLIC somidocuments
  PUBLIC somiscripting_core
  PUBLIC somiconditions
)
