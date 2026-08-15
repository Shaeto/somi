string(APPEND SOMI_IPC_CXX_FLAGS ${CMAKE_CXX_FLAGS} " -I${LIBXML2_INCLUDE_DIRS}")

add_custom_command(
  OUTPUT ${CMAKE_CURRENT_SOURCE_DIR}/blib/arch/auto/SOMI/Log/Parser/Parser.so
  BYPRODUCTS ${CMAKE_CURRENT_SOURCE_DIR}/Makefile
  COMMAND /usr/bin/perl Makefile.PL
    -current_source_dir=${CMAKE_CURRENT_SOURCE_DIR} -current_binary_dir=${CMAKE_CURRENT_BINARY_DIR}
    -top_source_dir="${CMAKE_SOURCE_DIR}" -top_binary_dir="${CMAKE_BINARY_DIR}" -cxxflags=${SOMI_IPC_CXX_FLAGS}
  COMMAND make
  DEPENDS Makefile.PL
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
)

add_custom_target(
  perlxs_log_parser ALL
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/blib/arch/auto/SOMI/Log/Parser/Parser.so
)

set_property(
  TARGET perlxs_log_parser
  APPEND
  PROPERTY ADDITIONAL_CLEAN_FILES
    ${CMAKE_CURRENT_SOURCE_DIR}/Parser.o
)

add_test(
  NAME somi_perl_test_logs_parser
  COMMAND perl "-MExtUtils::Command::MM"
    "-e" "test_harness(0, '${CMAKE_SOURCE_DIR}/lib/perl', '${CMAKE_CURRENT_SOURCE_DIR}/lib',
    '${CMAKE_CURRENT_SOURCE_DIR}/blib/lib', '${CMAKE_CURRENT_SOURCE_DIR}/blib/arch')"
    "${CMAKE_CURRENT_SOURCE_DIR}/t/*.t"
)
set_tests_properties(somi_perl_test_logs_parser PROPERTIES ENVIRONMENT "SOMI_ROOT=${CMAKE_SOMI_TESTS_ROOT_DIRECTORY}")

install(CODE "execute_process(COMMAND make install WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})")
