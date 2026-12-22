install (FILES somi.dic DESTINATION ${SOMI_DATADIR})

add_executable(mkdictbi mkdictbi.cpp)
target_link_libraries(mkdictbi -loflog -lofstd -ldcmdata)

add_executable(mkdeftag mkdeftag.cpp)
target_link_libraries(mkdeftag -loflog -lofstd -ldcmdata)

make_directory( "${CMAKE_CURRENT_BINARY_DIR}/include/somi/dicom" )

add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/somidict.cpp
  COMMAND mkdictbi -o "${CMAKE_CURRENT_BINARY_DIR}/somidict.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/somi.dic"
  DEPENDS somi.dic mkdictbi
)

add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/include/somi/dicom/somitag.h
  COMMAND mkdeftag -o "${CMAKE_CURRENT_BINARY_DIR}/include/somi/dicom/somitag.h" "${CMAKE_CURRENT_SOURCE_DIR}/somi.dic"
  DEPENDS somi.dic mkdeftag
)

add_library(somidicom
  dictionary.cpp
  "${CMAKE_CURRENT_BINARY_DIR}/somidict.cpp"
  "${CMAKE_CURRENT_BINARY_DIR}/include/somi/dicom/somitag.h"
  path.cpp
  uid.cpp
  uidcodes.cpp
  syntax.cpp
  deflist.cpp
  access.cpp
  conformance.cpp
  dcm2json.cpp
  utils.cpp
  error.cpp
)

target_include_directories(somidicom
  PUBLIC include
  PUBLIC "${CMAKE_CURRENT_BINARY_DIR}/include"
)

target_link_libraries(somidicom
  PRIVATE nssomi_warnings
  PUBLIC somiutils
  PUBLIC -ldcmdata
)

add_library(somidcmnet
  scu.cpp
  scudcm.cpp
  scufile.cpp
  scuweb.cpp
  datastorage.cpp
  archive.cpp
  dicomdirmanager.cpp
  file_container.cpp
  file_tpl_parser_handler.cpp
  named_locker.cpp
  nevtrptlst.cpp
  callback_stream.cpp
)

target_include_directories(somidcmnet
  PUBLIC include
  PRIVATE ${OPENSSL_INCLUDE_DIR}
  PRIVATE ${CURL_INCLUDE_DIRS}
)

target_link_libraries(somidcmnet
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PUBLIC somibase
  PUBLIC somicrypto
  PUBLIC sominet
  PUBLIC somiutils
  PUBLIC somilogger
  PUBLIC jsoncpp
  PUBLIC xmlcpp
  PUBLIC somistringtemplate
  PUBLIC somiaction
  PUBLIC -ldcmnet -ldcmtls
  PUBLIC ${OPENSSL_LIBRARIES}
  PUBLIC ${CURL_LIBRARIES}
)

add_library(somidcmnetcore
  scu.cpp
  scudcm.cpp
)

target_include_directories(somidcmnetcore
  PUBLIC include
)

target_compile_definitions(somidcmnetcore PRIVATE SOMI_DICOM_NETWORK_CORE=1)

target_link_libraries(somidcmnetcore
  PUBLIC somibase
  PUBLIC somicrypto
  PUBLIC sominet
  PUBLIC somiutils
  PUBLIC somilogger
  PUBLIC somiaction
)

add_subdirectory(t)
