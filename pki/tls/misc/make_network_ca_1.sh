#!/usr/bin/sh

DIR=$(dirname "$(realpath $0)")

export OPENSSL_CONF="$DIR/../../CA/openssl.cnf"

pushd $DIR/../../CA
# generate a private key
openssl ecparam -genkey -name secp384r1 -noout | openssl ec -aes256 -out private/novoscript-network-ca-1.key
openssl req -new -out novoscript-network-ca-1.csr -key private/novoscript-network-ca-1.key -extensions v3_intermediate_ca
openssl ca -extensions v3_intermediate_ca -days 5475 -cert certs/novoscript-ca-1.crt -keyfile private/novoscript-ca-1.key -in novoscript-network-ca-1.csr -out novoscript-network-ca-1.crt
popd
