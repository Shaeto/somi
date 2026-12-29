set(widget_table automationTable)
set(widget_path automation/process)
set(widget_target "${widget_table}_widget")

add_custom_target( ${widget_target} ALL COMMENT "Generating widget for ${widget_table}" )

make_directory( "${CMAKE_CURRENT_BINARY_DIR}/assets/js")
add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/assets/js/${widget_table}.mjs
  COMMAND ${CMAKE_SOURCE_DIR}/web/widgets/g/schema2tmpl.pl ${CMAKE_SOURCE_DIR}/schemas/${widget_table}.json
    ${CMAKE_SOURCE_DIR}/web/widgets/g/table_entry.mt > ${CMAKE_CURRENT_BINARY_DIR}/assets/js/${widget_table}.mjs
  DEPENDS ${CMAKE_SOURCE_DIR}/schemas/${widget_table}.json
    ${CMAKE_SOURCE_DIR}/web/widgets/g/schema2tmpl.pl
    ${CMAKE_SOURCE_DIR}/web/widgets/g/table_entry.mt
)
target_sources(${widget_target} PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/assets/js/${widget_table}.mjs)

list(APPEND controllers
  list add view edit
)

set(ctrl_files)

foreach(name IN LISTS controllers)
add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/${name}.mt
  COMMAND ${CMAKE_SOURCE_DIR}/web/widgets/g/schema2tmpl.pl ${CMAKE_SOURCE_DIR}/schemas/${widget_table}.json
    ${CMAKE_SOURCE_DIR}/web/widgets/g/table_${name}.mt > ${CMAKE_CURRENT_BINARY_DIR}/${name}.mt
  DEPENDS ${CMAKE_SOURCE_DIR}/schemas/${widget_table}.json
    ${CMAKE_SOURCE_DIR}/web/widgets/g/schema2tmpl.pl
    ${CMAKE_SOURCE_DIR}/web/widgets/g/table_${name}.mt
)
target_sources(${widget_target} PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/${name}.mt)
list(APPEND ctrl_files ${CMAKE_CURRENT_BINARY_DIR}/${name}.mt)
endforeach()

install(FILES widget.yaml widget.pm ${ctrl_files}
  DESTINATION ${SOMI_DATADIR}/web/widgets/${widget_path}
  PERMISSIONS OWNER_WRITE OWNER_READ GROUP_READ WORLD_READ
)

install(FILES ${CMAKE_CURRENT_BINARY_DIR}/assets/js/${widget_table}.mjs
  DESTINATION ${SOMI_DATADIR}/web/widgets/${widget_path}/assets/js
  PERMISSIONS OWNER_WRITE OWNER_READ GROUP_READ WORLD_READ
)

install(
  DIRECTORY assets
  DESTINATION ${SOMI_DATADIR}/web/widgets/${widget_path}
  FILE_PERMISSIONS OWNER_WRITE OWNER_READ GROUP_READ WORLD_READ
  FILES_MATCHING
  PATTERN "*.css"
  PATTERN "*.js"
  PATTERN "*.mjs"
  PATTERN "*.json"
  PATTERN ".htaccess"
  PATTERN "t" EXCLUDE
  REGEX "\/t\/" EXCLUDE
)

add_test(
  NAME ${widget_target}_tests
  COMMAND perl "-MExtUtils::Command::MM"
    "-e" "test_harness(0, '${CMAKE_SOURCE_DIR}/lib/perl', '${CMAKE_SOURCE_DIR}/web/lib', '${CMAKE_CURRENT_SOURCE_DIR}', '${CMAKE_CURRENT_SOURCE_DIR}/t/lib')"
    ${CMAKE_CURRENT_SOURCE_DIR}/t/*.t
)

set_tests_properties(${widget_target}_tests
  PROPERTIES ENVIRONMENT "SOMI_ROOT=${CMAKE_SOMI_TESTS_ROOT_DIRECTORY};SOMI_WIDGETS_PATHS=${CMAKE_SOMI_TESTS_WIDGETS_PATHS}"
)
