#!/usr/bin/sh

echo "Uncomment below lines to generate new support key"

rm support_server support_server.pub
echo "Server Key"
ssh-keygen -t ed25519 -C "NS-SOMI Remote Support Server Key" -f support_server

rm support_client support_client.pub
echo "Client Key"
ssh-keygen -t ed25519 -C "NS-SOMI Remote Support Client Key" -f support_client
