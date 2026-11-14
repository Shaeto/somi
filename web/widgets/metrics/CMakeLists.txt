install(
  FILES widget.yaml widget.pm
  DESTINATION ${SOMI_DATADIR}/web/widgets/metrics
  PERMISSIONS OWNER_WRITE OWNER_READ GROUP_READ WORLD_READ
)

install(
  DIRECTORY assets
  DESTINATION ${SOMI_DATADIR}/web/widgets/metrics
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
  NAME metrics_tests
  COMMAND perl "-MExtUtils::Command::MM"
    "-e" "test_harness(0, '${CMAKE_SOURCE_DIR}/lib/perl', '${CMAKE_CURRENT_SOURCE_DIR}', '${CMAKE_CURRENT_SOURCE_DIR}/t/lib')"
    ${CMAKE_CURRENT_SOURCE_DIR}/t/*.t
)

set_tests_properties(metrics_tests PROPERTIES ENVIRONMENT "SOMI_ROOT=${CMAKE_SOMI_TESTS_ROOT_DIRECTORY}")
