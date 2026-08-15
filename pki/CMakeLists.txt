install(DIRECTORY DESTINATION ${SOMI_LOCALSTATEDIR}/pki/CA/private)
install(DIRECTORY DESTINATION ${SOMI_LOCALSTATEDIR}/pki/CA/certs)
install(DIRECTORY DESTINATION ${SOMI_LOCALSTATEDIR}/pki/tls/private)
install(DIRECTORY DESTINATION ${SOMI_LOCALSTATEDIR}/pki/tls/certs)

install(
  FILES tls/dh_1024_default.pem tls/dh_2048_default.pem tls/dh_4096_default.pem
  DESTINATION ${SOMI_LOCALSTATEDIR}/pki/tls
)

install(
  PROGRAMS tools/make_self_signed_router_cert tools/make_signed_router_cert tools/web_make_self_signed_router_cert
    tools/web_make_signed_router_cert
  DESTINATION ${SOMI_DATADIR}/tools/pki
)
