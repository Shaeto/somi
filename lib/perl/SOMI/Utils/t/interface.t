use Test::More tests => 2;

BEGIN { use_ok('SOMI::Utils::Interface') }

#########################

ok(SOMI::Utils::Interface::list_network_interfaces()->[0] eq '200');
