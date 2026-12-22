make_directory( "${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/g" )

list(APPEND tables "${SOMI_PROPERTIES_TABLE_LIST}")

add_library(somiproperties
  library.cpp man.cpp error.cpp json_table.cpp json_scalar.cpp index.cpp uptime.cpp
  machine.cpp storage.cpp
  syntaxconf.cpp json_syntaxconf.cpp
  auditor_useraccount.cpp auditor_clientaccount.cpp
  class_certificatetable.cpp
  class_cryptokeytable.cpp
)

foreach(name IN LISTS tables)
string(REPLACE Table Entry entry_name ${name})
string(TOLOWER "${entry_name}.h" header_name)
add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/${header_name}
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl -o ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/${header_name}
    --arg schema=${CMAKE_SOURCE_DIR}/schemas/${name}.json ${CMAKE_CURRENT_SOURCE_DIR}/g/config_record_h.mt
  DEPENDS ${CMAKE_SOURCE_DIR}/schemas/${name}.json
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl ${CMAKE_CURRENT_SOURCE_DIR}/g/genutils.pm
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/config_record_h.mt
)
target_sources(somiproperties PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/${header_name})

string(TOLOWER "${entry_name}.cpp" cpp_name)
add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/${cpp_name}
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl -o ${CMAKE_CURRENT_BINARY_DIR}/${cpp_name}
    --arg schema=${CMAKE_SOURCE_DIR}/schemas/${name}.json ${CMAKE_CURRENT_SOURCE_DIR}/g/config_record_cpp.mt
  DEPENDS ${CMAKE_SOURCE_DIR}/schemas/${name}.json
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl ${CMAKE_CURRENT_SOURCE_DIR}/g/genutils.pm
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/config_record_cpp.mt
)
target_sources(somiproperties PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/${cpp_name})

string(TOLOWER "json_${entry_name}.h" header_name)
add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/${header_name}
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl -o ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/${header_name}
    --arg schema=${CMAKE_SOURCE_DIR}/schemas/${name}.json ${CMAKE_CURRENT_SOURCE_DIR}/g/config_entry_json_h.mt
  DEPENDS ${CMAKE_SOURCE_DIR}/schemas/${name}.json
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl ${CMAKE_CURRENT_SOURCE_DIR}/g/genutils.pm
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/config_entry_json_h.mt
)
target_sources(somiproperties PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/${header_name})

string(TOLOWER "json_${entry_name}.cpp" cpp_name)
add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/${cpp_name}
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl -o ${CMAKE_CURRENT_BINARY_DIR}/${cpp_name}
    --arg schema=${CMAKE_SOURCE_DIR}/schemas/${name}.json ${CMAKE_CURRENT_SOURCE_DIR}/g/config_entry_json_cpp.mt
  DEPENDS ${CMAKE_SOURCE_DIR}/schemas/${name}.json
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl ${CMAKE_CURRENT_SOURCE_DIR}/g/genutils.pm
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/config_entry_json_cpp.mt
)
target_sources(somiproperties PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/${cpp_name})

string(TOLOWER "json_${name}.h" header_name)
add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/${header_name}
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl -o ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/${header_name}
    --arg schema=${CMAKE_SOURCE_DIR}/schemas/${name}.json ${CMAKE_CURRENT_SOURCE_DIR}/g/config_table_json_h.mt
  DEPENDS ${CMAKE_SOURCE_DIR}/schemas/${name}.json
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl ${CMAKE_CURRENT_SOURCE_DIR}/g/genutils.pm
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/config_table_json_h.mt
)
target_sources(somiproperties PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/${header_name})

string(TOLOWER "json_${name}.cpp" cpp_name)
add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/${cpp_name}
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl -o ${CMAKE_CURRENT_BINARY_DIR}/${cpp_name}
    --arg schema=${CMAKE_SOURCE_DIR}/schemas/${name}.json ${CMAKE_CURRENT_SOURCE_DIR}/g/config_table_json_cpp.mt
  DEPENDS ${CMAKE_SOURCE_DIR}/schemas/${name}.json
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl ${CMAKE_CURRENT_SOURCE_DIR}/g/genutils.pm
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/config_table_json_cpp.mt
)
target_sources(somiproperties PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/${cpp_name})
endforeach()

foreach(name IN LISTS tables)
string(TOLOWER "${name}.h" header_name)
add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/${header_name}
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl -o ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/${header_name}
    --arg schema=${CMAKE_SOURCE_DIR}/schemas/${name}.json ${CMAKE_CURRENT_SOURCE_DIR}/g/config_table_h.mt
  DEPENDS ${CMAKE_SOURCE_DIR}/schemas/${name}.json
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl ${CMAKE_CURRENT_SOURCE_DIR}/g/genutils.pm
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/config_table_h.mt
)
target_sources(somiproperties PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/${header_name})

string(TOLOWER "${name}.cpp" cpp_name)
add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/${cpp_name}
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl -o ${CMAKE_CURRENT_BINARY_DIR}/${cpp_name}
    --arg schema=${CMAKE_SOURCE_DIR}/schemas/${name}.json ${CMAKE_CURRENT_SOURCE_DIR}/g/config_table_cpp.mt
  DEPENDS ${CMAKE_SOURCE_DIR}/schemas/${name}.json
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl ${CMAKE_CURRENT_SOURCE_DIR}/g/genutils.pm
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/config_table_cpp.mt
)
target_sources(somiproperties PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/${cpp_name})
endforeach()

add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/scalars.h
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl -o ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/scalars.h
    --arg schema=${CMAKE_SOURCE_DIR}/schemas/scalars.json ${CMAKE_CURRENT_SOURCE_DIR}/g/config_scalars_h.mt
  DEPENDS ${CMAKE_SOURCE_DIR}/schemas/scalars.json
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl ${CMAKE_CURRENT_SOURCE_DIR}/g/genutils.pm
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/config_scalars_h.mt
)
target_sources(somiproperties PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/scalars.h)

add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/json_scalars.h
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl -o ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/json_scalars.h
    --arg schema=${CMAKE_SOURCE_DIR}/schemas/scalars.json ${CMAKE_CURRENT_SOURCE_DIR}/g/config_scalars_json_h.mt
  DEPENDS ${CMAKE_SOURCE_DIR}/schemas/scalars.json
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/config_scalars_json_h.mt
)
target_sources(somiproperties PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/json_scalars.h)

add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/json_scalars.cpp
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl -o ${CMAKE_CURRENT_BINARY_DIR}/json_scalars.cpp
    --arg schema=${CMAKE_SOURCE_DIR}/schemas/scalars.json ${CMAKE_CURRENT_SOURCE_DIR}/g/config_scalars_json_cpp.mt
  DEPENDS ${CMAKE_SOURCE_DIR}/schemas/scalars.json
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl ${CMAKE_CURRENT_SOURCE_DIR}/g/genutils.pm
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/config_scalars_json_cpp.mt
)
target_sources(somiproperties PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/json_scalars.cpp)

foreach(name IN LISTS tables)
list(APPEND mt_args --arg schema=${CMAKE_SOURCE_DIR}/schemas/${name}.json)
list(APPEND data_h_depends ${CMAKE_SOURCE_DIR}/schemas/${name}.json)
endforeach()

list(APPEND mt_args --arg schema=${CMAKE_SOURCE_DIR}/schemas/scalars.json)
list(APPEND data_h_depends ${CMAKE_SOURCE_DIR}/schemas/scalars.json)

add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/names.h
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl -o ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/names.h
    ${mt_args} ${CMAKE_CURRENT_SOURCE_DIR}/g/config_names_h.mt
  DEPENDS ${data_h_depends}
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl ${CMAKE_CURRENT_SOURCE_DIR}/g/genutils.pm
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/config_names_h.mt
)
target_sources(somiproperties PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/names.h)

add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/urn.h
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl -o ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/urn.h
    ${mt_args} ${CMAKE_CURRENT_SOURCE_DIR}/g/config_urn_h.mt
  DEPENDS ${data_h_depends}
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl ${CMAKE_CURRENT_SOURCE_DIR}/g/genutils.pm
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/config_urn_h.mt
)
target_sources(somiproperties PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/urn.h)

add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/g/man_sub_all.inl
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl -o ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/g/man_sub_all.inl
    ${mt_args} ${CMAKE_CURRENT_SOURCE_DIR}/g/man_sub_all_inl.mt
  DEPENDS ${data_h_depends}
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl ${CMAKE_CURRENT_SOURCE_DIR}/g/genutils.pm
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/man_sub_all_inl.mt
)
target_sources(somiproperties PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/g/man_sub_all.inl)

add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/entities.h
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl -o ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/entities.h
    ${mt_args} ${CMAKE_CURRENT_SOURCE_DIR}/g/config_data_h.mt
  DEPENDS ${data_h_depends}
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl ${CMAKE_CURRENT_SOURCE_DIR}/g/genutils.pm
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/config_data_h.mt
)
target_sources(somiproperties PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/entities.h)

add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/json_storage.h
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl -o ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/json_storage.h
    ${mt_args} ${CMAKE_CURRENT_SOURCE_DIR}/g/storage_json_h.mt
  DEPENDS ${data_h_depends}
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/storage_json_h.mt
)
target_sources(somiproperties PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/include/somi/properties/json_storage.h)

add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/json_storage.cpp
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl -o ${CMAKE_CURRENT_BINARY_DIR}/json_storage.cpp
    ${mt_args} ${CMAKE_CURRENT_SOURCE_DIR}/g/storage_json_cpp.mt
  DEPENDS ${data_h_depends}
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/schema2mt.pl ${CMAKE_CURRENT_SOURCE_DIR}/g/genutils.pm
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/g/storage_json_cpp.mt
)
target_sources(somiproperties PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/json_storage.cpp)

target_include_directories(somiproperties PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include" "${CMAKE_CURRENT_BINARY_DIR}/include")

target_link_libraries(somiproperties
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PUBLIC somibase
  PUBLIC somicrypto
  PUBLIC jsoncpp
  PUBLIC somiconditions
  PUBLIC somiaction
  PUBLIC somiwebapi
  PUBLIC somidicom
  PUBLIC somimachine
  PUBLIC -lofstd
)

add_subdirectory(t)
