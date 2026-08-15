use Test::More tests => 5;
BEGIN { use_ok('SOMI::Config::Table') };

my $x = SOMI::Config::Table->new();
ok($x);

$x = SOMI::Config::Table->load('aeRemoteTable');
ok($x);

diag($x->num, ' nodes');
my $r = $x->rec(0);

ok($r);

ok(length $r->get('aeRemoteAETitle'));

diag($r->get('aeRemoteAETitle'), ' ae title');
