# stub, must be replaced by the doc CMakeLists.txt

find_program(BASH bash HINTS /bin)

add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/users_guide.htm
  COMMAND ${CMAKE_COMMAND} -E env ${BASH} -c "echo \"<html>the documentation.</html>\" > ${CMAKE_CURRENT_BINARY_DIR}/users_guide.htm"
  VERBATIM
)

add_custom_target(manual ALL DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/users_guide.htm)

install(
  FILES ${CMAKE_CURRENT_BINARY_DIR}/users_guide.htm
  DESTINATION ${SOMI_DOCDIR}/manual
)
