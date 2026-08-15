use Test::More tests => 4;
BEGIN { use_ok('SOMI::Logs::Parser') };

sub _match3 {
    return scalar(@_) == 6 && $_[0] eq $_[3] && $_[1] eq $_[4] && $_[2] eq $_[5];
}

my $l = SOMI::Logs::Parser->new();
ok($l);
ok(_match3($l->ParseCID(\'Hello World, CID: 123456789012'), 123456789012, 13, 17));
ok(_match3($l->ParseCID(\'CID: 123456789012, That’s what they said about being alive!'), 123456789012, 0, 17));
