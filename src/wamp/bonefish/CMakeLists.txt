set(SOURCES
    bonefish/broker/wamp_broker.cpp
    bonefish/common/wamp_message_processor.cpp
    bonefish/dealer/wamp_dealer.cpp
    bonefish/auth/wamp_auth.cpp
    bonefish/identifiers/wamp_session_id_factory.cpp
    bonefish/messages/wamp_call_options.cpp
    bonefish/messages/wamp_hello_details.cpp
    bonefish/messages/wamp_invocation_details.cpp
    bonefish/messages/wamp_message_defaults.cpp
    bonefish/messages/wamp_message_factory.cpp
    bonefish/messages/wamp_message_type.cpp
    bonefish/messages/wamp_result_details.cpp
    bonefish/messages/wamp_welcome_details.cpp
    bonefish/messages/wamp_yield_options.cpp
    bonefish/messages/wamp_challenge_extra.cpp
    bonefish/roles/wamp_role_type.cpp
    bonefish/auth/wamp_authmethod_type.cpp
    bonefish/router/wamp_router.cpp
    bonefish/router/wamp_router_impl.cpp
    bonefish/serialization/json_serializer.cpp
    bonefish/serialization/msgpack_serializer.cpp
    bonefish/session/wamp_session_state.cpp
    bonefish/trace/trace.cpp
    bonefish/utility/wamp_uri.cpp
    bonefish/rawsocket/rawsocket_server.cpp
    bonefish/rawsocket/rawsocket_server_impl.cpp
    bonefish/rawsocket/rawsocket_transport.cpp
    bonefish/rawsocket/tcp_listener.cpp
    bonefish/rawsocket/uds_listener.cpp
    bonefish/rawsocket/tcp_ws_listener.cpp
    bonefish/rawsocket/uds_ws_listener.cpp
    bonefish/websocket/websocket_protocol.cpp
)

add_library(somibonefish STATIC ${SOURCES})

target_link_libraries(somibonefish
  PRIVATE nssomi_options
  PUBLIC ${Boost_LIBRARIES}
  PUBLIC msgpack-cxx
  PUBLIC jsoncpp
  PUBLIC somiutils
  PUBLIC sominet
  PUBLIC somiauth
)

target_include_directories(somibonefish
  PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
)
