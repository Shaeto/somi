install(
  DIRECTORY Data HTML Net SOMI PDF RRD String Text
  DESTINATION ${PERL_VENDORLIB}
  FILES_MATCHING PATTERN "*.pm"
  PATTERN "t" EXCLUDE
  REGEX "\/t\/" EXCLUDE
  PATTERN "g" EXCLUDE
  REGEX "\/g\/" EXCLUDE
)

add_subdirectory("SOMI-Dicom")
add_subdirectory("SOMI-Dsi")
add_subdirectory("SOMI-Hash")
add_subdirectory("SOMI-IPC")
add_subdirectory("SOMI-Log-Parser")

add_test(
  NAME somi_perl_test
  COMMAND perl "-MExtUtils::Command::MM"
    "-e" "test_harness(0,
      '${CMAKE_SOURCE_DIR}/lib/perl', '${CMAKE_CURRENT_SOURCE_DIR}/SOMI/t/lib'
      , '${CMAKE_CURRENT_SOURCE_DIR}/SOMI-Dicom/lib', '${CMAKE_CURRENT_SOURCE_DIR}/SOMI-Dicom/blib/lib', '${CMAKE_CURRENT_SOURCE_DIR}/SOMI-Dicom/blib/arch'
      , '${CMAKE_CURRENT_SOURCE_DIR}/SOMI-Dsi/lib', '${CMAKE_CURRENT_SOURCE_DIR}/SOMI-Dsi/blib/lib', '${CMAKE_CURRENT_SOURCE_DIR}/SOMI-Dsi/blib/arch'
      , '${CMAKE_CURRENT_SOURCE_DIR}/SOMI-Hash/lib', '${CMAKE_CURRENT_SOURCE_DIR}/SOMI-Hash/blib/lib', '${CMAKE_CURRENT_SOURCE_DIR}/SOMI-Hash/blib/arch'
     )"
    "${CMAKE_CURRENT_SOURCE_DIR}/SOMI/t/*.t"
)
set_tests_properties(somi_perl_test PROPERTIES
  ENVIRONMENT "SOMI_ROOT=${CMAKE_SOMI_TESTS_ROOT_DIRECTORY}"
  LABELS "perl"
  DISABLED ${NSSOMI_SKIP_PERL_TESTS}
)

add_test(
  NAME somi_perl_test_logs
  COMMAND perl "-MExtUtils::Command::MM"
    "-e" "test_harness(0,
      '${CMAKE_SOURCE_DIR}/lib/perl', '${CMAKE_CURRENT_SOURCE_DIR}/SOMI/t/lib'
      , '${CMAKE_CURRENT_SOURCE_DIR}/SOMI-Log-Parser/lib', '${CMAKE_CURRENT_SOURCE_DIR}/SOMI-Log-Parser/blib/lib', '${CMAKE_CURRENT_SOURCE_DIR}/SOMI-Log-Parser/blib/arch'
    )"
    "${CMAKE_CURRENT_SOURCE_DIR}/SOMI/Logs/t/*.t"
)
set_tests_properties(somi_perl_test_logs PROPERTIES
  ENVIRONMENT "SOMI_ROOT=${CMAKE_SOMI_TESTS_ROOT_DIRECTORY}"
  LABELS "perl"
  DISABLED ${NSSOMI_SKIP_PERL_TESTS}
)

add_test(
  NAME somi_perl_test_utils
  COMMAND perl "-MExtUtils::Command::MM"
    "-e" "test_harness(0, '${CMAKE_SOURCE_DIR}/lib/perl', '${CMAKE_CURRENT_SOURCE_DIR}/SOMI/Utils/t/lib')"
    "${CMAKE_CURRENT_SOURCE_DIR}/SOMI/Utils/t/*.t"
)
set_tests_properties(somi_perl_test_utils PROPERTIES
  ENVIRONMENT "SOMI_ROOT=${CMAKE_SOMI_TESTS_ROOT_DIRECTORY}"
  LABELS "perl"
  DISABLED ${NSSOMI_SKIP_PERL_TESTS}
)

add_test(
  NAME somi_perl_test_dicom
  COMMAND perl "-MExtUtils::Command::MM"
    "-e" "test_harness(0,
      '${CMAKE_SOURCE_DIR}/lib/perl', '${CMAKE_CURRENT_SOURCE_DIR}/SOMI/Dicom/t/lib'
      , '${CMAKE_CURRENT_SOURCE_DIR}/SOMI-Dicom/lib', '${CMAKE_CURRENT_SOURCE_DIR}/SOMI-Dicom/blib/lib', '${CMAKE_CURRENT_SOURCE_DIR}/SOMI-Dicom/blib/arch'
    )"
    "${CMAKE_CURRENT_SOURCE_DIR}/SOMI/Dicom/t/*.t"
)
set_tests_properties(somi_perl_test_dicom PROPERTIES
  ENVIRONMENT "SOMI_ROOT=${CMAKE_SOMI_TESTS_ROOT_DIRECTORY}"
  LABELS "perl"
  DISABLED ${NSSOMI_SKIP_PERL_TESTS}
)

add_test(
  NAME somi_perl_test_hl7
  COMMAND perl "-MExtUtils::Command::MM"
    "-e" "test_harness(0, '${CMAKE_SOURCE_DIR}/lib/perl', '${CMAKE_CURRENT_SOURCE_DIR}/SOMI/HL7/t/lib')"
    "${CMAKE_CURRENT_SOURCE_DIR}/SOMI/HL7/t/*.t"
)
set_tests_properties(somi_perl_test_hl7 PROPERTIES
  ENVIRONMENT "SOMI_ROOT=${CMAKE_SOMI_TESTS_ROOT_DIRECTORY}"
  LABELS "perl"
  DISABLED ${NSSOMI_SKIP_PERL_TESTS}
)
