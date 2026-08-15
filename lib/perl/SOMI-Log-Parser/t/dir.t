use Test::More tests => 7;
BEGIN { use_ok('SOMI::Logs::Parser') };

sub _match3 {
    return scalar(@_) == 6 && $_[0] eq $_[3] && $_[1] eq $_[4] && $_[2] eq $_[5];
}

my $l = SOMI::Logs::Parser->new();
ok($l);

ok(_match3($l->ParseDIR(\'Hello World, DIR: IN, CID: 123456789012'), 'in', 13, 7));
ok(_match3($l->ParseDIR(\'Hello World, DIR: OUT, CID: 123456789012'), 'out', 13, 8));
ok(_match3($l->ParseDIR(\'IN CID: 6383 [2019-01-14 20:54:18.934] {0.0.0.0:} -> {:28}'), 'in', 0, 2));
ok(_match3($l->ParseDIR(\'OUT CID: 6383 [2019-01-14 20:54:18.934] {0.0.0.0:} -> {:28}'), 'out', 0, 3));
ok(!defined($l->ParseDIR(\'Hello World, CID: 123456789012')));
