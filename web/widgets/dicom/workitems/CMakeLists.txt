set(widget_target "workitems")

install(
  FILES widget.yaml widget.pm
    list.mt
    details.mt
  DESTINATION ${SOMI_DATADIR}/web/widgets/dicom/workitems
  PERMISSIONS OWNER_WRITE OWNER_READ GROUP_READ WORLD_READ
)

install(
  DIRECTORY assets
  DESTINATION ${SOMI_DATADIR}/web/widgets/dicom/workitems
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
  NAME workitems_tests
  COMMAND perl "-MExtUtils::Command::MM"
    "-e" "test_harness(0, '${CMAKE_SOURCE_DIR}/lib/perl', '${CMAKE_SOURCE_DIR}/web/lib', '${CMAKE_CURRENT_SOURCE_DIR}', '${CMAKE_CURRENT_SOURCE_DIR}/t/lib')"
    ${CMAKE_CURRENT_SOURCE_DIR}/t/*.t
)

set_tests_properties(${widget_target}_tests
  PROPERTIES ENVIRONMENT "SOMI_ROOT=${CMAKE_SOMI_TESTS_ROOT_DIRECTORY};SOMI_WIDGETS_PATHS=${CMAKE_SOMI_TESTS_WIDGETS_PATHS}"
)
