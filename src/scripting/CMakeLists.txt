add_library(somiscripting_core factory.cpp interpreter.cpp module.cpp context.cpp lua_utils.cpp
  registry.cpp disk_registry.cpp cached_factory.cpp local_interpreter.cpp lua_mod_crypto.cpp lua_mod_dicom.cpp
  lua_mod_hl7.cpp lua_mod_kv.cpp lua_mod_sequence.cpp lua_mod_udt.cpp lua_mod_log.cpp lua_mod_sandbox.cpp
  lua_mod_ocr.cpp lua_mod_iconv.cpp lua_mod_loader.cpp lua_mod_print_to_log.cpp
  lua_mod_json.cpp lua_mod_conversion.cpp lua_mod_machine.cpp lua_mod_utils.cpp
  lua_mod_condition.cpp
  lua_mod_automation.cpp
  lua_mod_context.cpp
  core.cpp simple_factory.cpp
  library.cpp
)

add_library(somiscripting_net net.cpp lua_mod_dcm_network.cpp lua_mod_dcm_queue.cpp lua_mod_hl7_queue.cpp lua_mod_ipc.cpp)
add_library(somiscripting_automation automation.cpp lua_mod_automation.cpp lua_mod_ups.cpp)

target_include_directories(somiscripting_core PUBLIC include)
target_include_directories(somiscripting_core PUBLIC ${LUA_INCLUDE_DIR})

target_include_directories(somiscripting_net PUBLIC include)
target_include_directories(somiscripting_net PUBLIC ${LUA_INCLUDE_DIR})

target_include_directories(somiscripting_automation PUBLIC include)
target_include_directories(somiscripting_automation PUBLIC ${LUA_INCLUDE_DIR})

target_link_libraries(somiscripting_core
  PRIVATE nssomi_warnings
  PUBLIC somidata somicrypto jsoncpp somihl7 somidocuments somirepresentations somiconditions somiaction somiframes
  PUBLIC ${LUA_LIBRARIES}
  PUBLIC -ldcmimage -ldcmimgle
)

target_link_libraries(somiscripting_net
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PUBLIC somiscripting_core
  PUBLIC jsoncpp somihl7 somiproperties
  PUBLIC ${LUA_LIBRARIES}
)

target_link_libraries(somiscripting_automation
  PRIVATE nssomi_warnings
  PRIVATE nssomi_options
  PUBLIC jsoncpp somihl7 somiaction
  PUBLIC ${LUA_LIBRARIES}
)
