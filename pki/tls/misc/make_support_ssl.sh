#!/usr/bin/sh

DIR=$(dirname "$(realpath $0)")

export OPENSSL_CONF="$DIR/../../CA/openssl.cnf"

pushd $DIR/../../CA
#openssl ecparam -genkey -name secp384r1 -noout | openssl ec -aes256 -out private/support_client.key
#openssl req -new -out support_client.csr -key private/support_client.key -extensions v3_req
openssl ca -cert certs/novoscript-network-ca-1.crt -keyfile private/novoscript-network-ca-1.key -days 3650 -extensions v3_tls -in support_client.csr -out support_client.crt
popd
