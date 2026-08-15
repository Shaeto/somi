#!/usr/bin/sh

openssl genrsa -out localhost.key 2048
openssl req -new -sha256 -days 365 -out localhost.csr -key localhost.key -extensions v3_tls -config ../openssl.cnf
openssl x509 -req -sha256 -days 365 -extensions v3_tls -extfile ../openssl.cnf -in localhost.csr -CA ../../CA/network-ca-1.pem -CAkey ../../CA/private/network-ca-1.pem -out localhost.crt
