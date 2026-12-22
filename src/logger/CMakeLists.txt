add_library(somilogger
  logfactory.cpp
  library.cpp
)

target_include_directories(somilogger
  PUBLIC include
  PRIVATE ${ZLIB_INCLUDE_DIRS}
)

target_compile_definitions(somilogger
  PRIVATE ENABLE_LOGFACTORY_CONFIG
)

target_link_libraries(somilogger
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PUBLIC somibase somiutils
  PUBLIC ${YAMLCPP_LIBRARIES}
  PUBLIC ${ZLIB_LIBRARIES}
  PUBLIC ${SYSTEMD_LIBRARY}
)
