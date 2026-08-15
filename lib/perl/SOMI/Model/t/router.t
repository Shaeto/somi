use Test::More;

my $tests = 0;

BEGIN { use_ok('SOMI::Model::Router') }

#########################

my $x = SOMI::Model::Router::hostname;
ok( length($x), "get router hostname [$x]" );

$x = SOMI::Model::Router::get_ip_addresses;
ok( length($x), "get router ip addresses [$x]" );

done_testing();
