add_custom_command(
  OUTPUT ${CMAKE_CURRENT_SOURCE_DIR}/blib/arch/auto/SOMI/Dicom/Dicom.so
  BYPRODUCTS ${CMAKE_CURRENT_SOURCE_DIR}/Makefile
  COMMAND /usr/bin/perl Makefile.PL
    -current_source_dir=${CMAKE_CURRENT_SOURCE_DIR} -current_binary_dir=${CMAKE_CURRENT_BINARY_DIR}
    -top_source_dir="${CMAKE_SOURCE_DIR}" -top_binary_dir="${CMAKE_BINARY_DIR}" -cxxflags=${CMAKE_CXX_FLAGS}
  COMMAND make
  DEPENDS Makefile.PL somiutils somilogger somibase somidicom somidcmnetcore
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
)

add_custom_target(
  perlxs_dicom ALL
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/blib/arch/auto/SOMI/Dicom/Dicom.so
)

set_property(
  TARGET perlxs_dicom
  APPEND
  PROPERTY ADDITIONAL_CLEAN_FILES
    ${CMAKE_CURRENT_SOURCE_DIR}/DicomNetwork.o
    ${CMAKE_CURRENT_SOURCE_DIR}/Dicom.o
)

add_test(
  NAME somi_perl_test_dicom_lib
  COMMAND perl "-MExtUtils::Command::MM"
    "-e" "test_harness(0, '${CMAKE_SOURCE_DIR}/lib/perl', '${CMAKE_CURRENT_SOURCE_DIR}/lib',
    '${CMAKE_CURRENT_SOURCE_DIR}/blib/lib', '${CMAKE_CURRENT_SOURCE_DIR}/blib/arch')"
    "${CMAKE_CURRENT_SOURCE_DIR}/t/*.t"
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
)
set_tests_properties(somi_perl_test_dicom_lib PROPERTIES
  ENVIRONMENT "SOMI_ROOT=${CMAKE_SOMI_TESTS_ROOT_DIRECTORY}"
  LABELS "perl"
  DISABLED ${NSSOMI_SKIP_PERL_TESTS}
)

install(CODE "execute_process(COMMAND make install WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})")
