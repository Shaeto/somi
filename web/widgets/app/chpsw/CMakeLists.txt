install(
  FILES widget.yaml widget.pm
    form.mt result.mt confirm.mt
  DESTINATION ${SOMI_DATADIR}/web/widgets/page/chpsw
  PERMISSIONS OWNER_WRITE OWNER_READ GROUP_READ WORLD_READ
)

install(
  DIRECTORY assets
  DESTINATION ${SOMI_DATADIR}/web/widgets/page/chpsw
  FILE_PERMISSIONS OWNER_WRITE OWNER_READ GROUP_READ WORLD_READ
  FILES_MATCHING
  PATTERN "*.css"
  PATTERN "*.js"
  PATTERN "*.json"
  PATTERN ".htaccess"
  PATTERN "t" EXCLUDE
  REGEX "\/t\/" EXCLUDE
)

add_test(
  NAME admin_page_chpsw_tests
  COMMAND perl "-MExtUtils::Command::MM"
    "-e" "test_harness(0, '${CMAKE_SOURCE_DIR}/lib/perl', '${CMAKE_SOURCE_DIR}/web/lib', '${CMAKE_CURRENT_SOURCE_DIR}', '${CMAKE_CURRENT_SOURCE_DIR}/t/lib')"
    ${CMAKE_CURRENT_SOURCE_DIR}/t/*.t
)

set_tests_properties(admin_page_chpsw_tests PROPERTIES ENVIRONMENT "SOMI_ROOT=${CMAKE_SOMI_TESTS_ROOT_DIRECTORY}")
