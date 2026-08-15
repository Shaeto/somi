use Test::More tests => 8;
BEGIN { use_ok('SOMI::Model::Storages') };

my $x = SOMI::Model::Storages::load_storage();
ok($x, 'open storage');

my $studies = $x->studies;
ok($studies, 'get studies');

ok($studies && scalar(@{$studies}));

diag(scalar (@{$studies}) . ' studies');

my $s = $x->study($studies->[0]);
ok($s);

my $a = $s->arrival;
ok($a);
ok(ref($a) eq 'ARRAY');
ok($a->[0] && $a->[1]);
