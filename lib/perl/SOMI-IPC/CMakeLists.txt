string(APPEND SOMI_IPC_CXX_FLAGS ${CMAKE_CXX_FLAGS} " -I${LIBXML2_INCLUDE_DIRS}")

add_custom_command(
  OUTPUT ${CMAKE_CURRENT_SOURCE_DIR}/blib/arch/auto/SOMI/IPC/IPC.so
  BYPRODUCTS ${CMAKE_CURRENT_SOURCE_DIR}/Makefile
  COMMAND /usr/bin/perl Makefile.PL
    -current_source_dir=${CMAKE_CURRENT_SOURCE_DIR} -current_binary_dir=${CMAKE_CURRENT_BINARY_DIR}
    -top_source_dir="${CMAKE_SOURCE_DIR}" -top_binary_dir="${CMAKE_BINARY_DIR}" -cxxflags=${SOMI_IPC_CXX_FLAGS}
  DEPENDS Makefile.PL somiutils somicrypto xmlcpp
  COMMAND make
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
)

add_custom_target(
  perlxs_ipc ALL
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/blib/arch/auto/SOMI/IPC/IPC.so
)

set_property(
  TARGET perlxs_ipc
  APPEND
  PROPERTY ADDITIONAL_CLEAN_FILES
    ${CMAKE_CURRENT_SOURCE_DIR}/ipcclient.o
    ${CMAKE_CURRENT_SOURCE_DIR}/ipcevent.o
    ${CMAKE_CURRENT_SOURCE_DIR}/IPC.o
    ${CMAKE_CURRENT_SOURCE_DIR}/socket.o
)

install(CODE "execute_process(COMMAND make install WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})")
