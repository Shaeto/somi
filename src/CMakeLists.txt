add_subdirectory(tests)
add_subdirectory(base)
add_subdirectory(utils)
add_subdirectory(logger)
add_subdirectory(net)
add_subdirectory(http)
add_subdirectory(crypto)
add_subdirectory(machine)
add_subdirectory(sqlite3x)
add_subdirectory(jsoncpp)
add_subdirectory(xmlcpp)
add_subdirectory(api)
add_subdirectory(properties)
add_subdirectory(admin)
add_subdirectory(metrics)
add_subdirectory(data)
add_subdirectory(auditors)
add_subdirectory(frames)
add_subdirectory(hl7)
add_subdirectory(dicom)
add_subdirectory(documents)
add_subdirectory(repr)
add_subdirectory(action)
add_subdirectory(conditions)
add_subdirectory(scripting)
add_subdirectory(i2d)
add_subdirectory(stringtemplate)
add_subdirectory(webapi)
add_subdirectory(wamp)
add_subdirectory(workers)
add_subdirectory(auth)

add_executable(somiprop somiprop.cpp)

target_link_libraries(somiprop
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PRIVATE somiproperties
  PRIVATE somihttp
)

add_executable(somiipcd ipc.cpp ipcserver.cpp ipcman.cpp socket.cpp ipcevent.cpp)

target_link_libraries(somiipcd
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PRIVATE xmlcpp somiutils somibase
  PRIVATE -lofstd -loflog
)

add_executable(somid
  client.cpp
  qrcbs.cpp qrcbf.cpp qrcbm.cpp qrcbw.cpp qrcbu.cpp qrcbg.cpp dcmqrdbs.cpp caps.cpp
  somi.cpp globals.cpp logaccess.cpp process.cpp receiver.cpp
  storagebase.cpp storagedsk.cpp storage_local.cpp dcmdb.cpp
  aes.cpp localaes.cpp remoteaes.cpp storages.cpp routes.cpp acl.cpp automan.cpp monitor.cpp
  handler.cpp queues.cpp
  hl7.cpp hl7handler.cpp hl7receiver.cpp hl7service.cpp hl7acl.cpp hl7remote.cpp
  hl7routes.cpp enums.cpp stats.cpp
  priors.cpp classes.cpp messenger.cpp ipcclient.cpp socket.cpp ipcevent.cpp
  priorman.cpp pullman.cpp proxies.cpp proxyman.cpp authman.cpp
  commitq.cpp
  vnastudycomps.cpp vnastudyrets.cpp vna.cpp database.cpp database-pgsql.cpp compress.cpp
  th-lock.cpp stacktrace.cpp dcmquery.cpp
  logdcmtk.cpp
  conformance.cpp certificates.cpp incoming.cpp
)

target_include_directories(somid
  PRIVATE ${OPENSSL_INCLUDE_DIR} ${ZLIB_INCLUDE_DIRS}
  PRIVATE ${CURL_INCLUDE_DIRS}
  PRIVATE ${Boost_INCLUDE_DIRS}
)

target_link_libraries(somid
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PRIVATE jsoncpp xmlcpp somihl7 somihl7net somistringtemplate somiconditions
  PRIVATE somiscripting_core somiscripting_net somiscripting_automation
  PRIVATE somiaction sqlite3x
  PRIVATE somibase somiapi somiutils somilogger somidcmnet
  PRIVATE somiwebapi somiapi somiproperties somiwamp somimetrics
  PRIVATE ${SOMIPQXX_LIBRARIES}
  PRIVATE ${OPENSSL_LIBRARIES}
  PRIVATE ${ZLIB_LIBRARIES} ${ZIP_LIBRARY}
  PRIVATE ${CURL_LIBRARIES}
#  PRIVATE ${Boost_THREAD_LIBRARY} ${Boost_SYSTEM_LIBRARY} ${Boost_CHRONO_LIBRARY}
  PRIVATE -lofstd -loflog -ldcmdata -ldcmnet -ldcmtls -ldcmxml
  PRIVATE -ldcmimage -ldcmjpls -ldcmtkcharls -ldcmjp2k -ldcmjpeg -lijg8 -lijg12 -lijg16 -ldcmimgle
  PRIVATE -lbfd -lcap
  PRIVATE ${YAMLCPP_LIBRARIES}
  PRIVATE ${CMAKE_THREAD_LIBS_INIT}
)

add_executable(dcmsuexec dcmsuexec.cpp)

add_executable(dumpdsi dumpdsi.cpp)

target_link_libraries(dumpdsi
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PRIVATE somibase somiutils somilogger jsoncpp
  PRIVATE -lofstd -loflog -ldcmdata
)

add_executable(crt2xml crt2xml.cpp)

target_link_libraries(crt2xml
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PRIVATE ${OPENSSL_LIBRARIES}
)

add_executable(checkdsi checkdsi.cpp)

target_compile_definitions(checkdsi
  PRIVATE _DSI_TEST_ENVIRONMENT_ _DSI_NO_DCMTK_
)

target_link_libraries(checkdsi
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PRIVATE somibase somiutils somilogger
  PRIVATE ${ZLIB_LIBRARIES}
  PRIVATE -lofstd -loflog -ldcmdata
)

add_executable(dcm2dsi dcm2dsi.cpp)

target_compile_definitions(dcm2dsi
  PRIVATE _DSI_TEST_ENVIRONMENT_
)

target_link_libraries(dcm2dsi
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PRIVATE somibase somiutils
  PRIVATE ${ZLIB_LIBRARIES}
  PRIVATE -lofstd -loflog -ldcmdata
)

add_executable(somiipc dcmipc.cpp socket.cpp ipcclient.cpp ipcevent.cpp)

target_link_libraries(somiipc
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PRIVATE xmlcpp somiutils somibase
  PRIVATE -lofstd -loflog
)

add_executable(somilua
  somilua.cpp
  storagedsk.cpp
  storagebase.cpp
  enums.cpp
  th-lock.cpp
)

target_include_directories(somilua
  PRIVATE ${OPENSSL_INCLUDE_DIR} ${ZLIB_INCLUDE_DIRS}
  PRIVATE ${CURL_INCLUDE_DIRS}
)

target_compile_definitions(somilua
  PRIVATE SCU_DISABLE_FILTERING _DCMLUA_CMDLINE_ AES_ONLY_REMOTES
)

target_link_libraries(somilua
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PRIVATE xmlcpp sqlite3x somiscripting_core somistringtemplate somiproperties somilogger somibase somidcmnet
  PRIVATE ${SOMIPQXX_LIBRARIES}
  PRIVATE ${OPENSSL_LIBRARIES} ${ZLIB_LIBRARIES}
  PRIVATE ${CURL_LIBRARIES}
  PRIVATE -lofstd -loflog -ldcmdata -ldcmnet -ldcmtls
  PRIVATE -ldcmjpls -ldcmtkcharls -ldcmjp2k -ldcmjpeg -lijg8 -lijg12 -lijg16
)

add_executable(somiscucheck somiscucheck.cpp enums.cpp classes.cpp)

target_compile_definitions(somiscucheck
  PRIVATE NO_WEBSCU _DSI_TEST_ENVIRONMENT_ AES_ONLY_REMOTES SCU_DISABLE_FILTERING SCU_DISABLE_CODECS CLASSES_DISABLE_AES
)

target_include_directories(somiscucheck
  PRIVATE ${OPENSSL_INCLUDE_DIR} ${ZLIB_INCLUDE_DIRS}
)

target_link_libraries(somiscucheck
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PRIVATE jsoncpp xmlcpp somirepresentations somiproperties somiutils somilogger somibase somidicom somidcmnet
  PRIVATE ${OPENSSL_LIBRARIES} ${ZLIB_LIBRARIES}
  PRIVATE -lofstd -loflog -ldcmdata -ldcmnet -ldcmtls
)

add_executable(somiscu somiscu.cpp enums.cpp classes.cpp)

target_compile_definitions(somiscu
  PRIVATE WEBSCUCHECK _DSI_TEST_ENVIRONMENT_ AES_ONLY_REMOTES SCU_DISABLE_FILTERING SCU_DISABLE_CODECS CLASSES_DISABLE_AES
)

target_include_directories(somiscu
  PRIVATE ${OPENSSL_INCLUDE_DIR} ${ZLIB_INCLUDE_DIRS}
  PRIVATE ${CURL_INCLUDE_DIRS}
)

target_link_libraries(somiscu
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PRIVATE jsoncpp xmlcpp sqlite3x somistringtemplate somirepresentations somiproperties somiutils somilogger somibase somidcmnet
  PRIVATE ${OPENSSL_LIBRARIES} ${ZLIB_LIBRARIES}
  PRIVATE ${CURL_LIBRARIES}
  PRIVATE -lofstd -loflog -ldcmdata -ldcmnet -ldcmtls
)

add_executable(hl7scu hl7scu.cpp)

target_include_directories(hl7scu
  PRIVATE ${OPENSSL_INCLUDE_DIR}
)

target_link_libraries(hl7scu
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PRIVATE somihl7 somihl7net
  PRIVATE -lofstd -loflog
)

# add_executable(anytest)

install(TARGETS somid somiipcd dcmsuexec DESTINATION sbin)
install(TARGETS somiprop dumpdsi crt2xml checkdsi dcm2dsi somiipc somilua somiscucheck somiscu hl7scu DESTINATION bin)
