set(widget_path general)
set(widget_target "general_settings_widget")

add_custom_target( ${widget_target} ALL COMMENT "Generating widget for general settings" )

set(ctrl_files)

add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/settings.mt
  COMMAND ${CMAKE_SOURCE_DIR}/web/widgets/g/schema2tmpl.pl ${CMAKE_SOURCE_DIR}/schemas/scalars.json
    ${CMAKE_SOURCE_DIR}/web/widgets/g/general_settings.mt > ${CMAKE_CURRENT_BINARY_DIR}/settings.mt
  DEPENDS ${CMAKE_SOURCE_DIR}/schemas/scalars.json
    ${CMAKE_SOURCE_DIR}/web/widgets/g/schema2tmpl.pl
    ${CMAKE_SOURCE_DIR}/web/widgets/g/general_settings.mt
)

target_sources(${widget_target} PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/settings.mt)
list(APPEND ctrl_files ${CMAKE_CURRENT_BINARY_DIR}/settings.mt)

install(
  FILES widget.yaml widget.pm ${ctrl_files}
  DESTINATION ${SOMI_DATADIR}/web/widgets/${widget_path}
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
