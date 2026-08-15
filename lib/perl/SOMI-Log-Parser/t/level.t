use Test::More tests => 3;
BEGIN { use_ok('SOMI::Logs::Parser') };

sub _match3 {
    return scalar(@_) == 6 && $_[0] eq $_[3] && $_[1] eq $_[4] && $_[2] eq $_[5];
}

my $l = SOMI::Logs::Parser->new();
ok($l);
ok(_match3($l->ParseLevel(\'Level: AUDIT, Hello World, CID: 123456789012'), 'audit', 0, 12));
