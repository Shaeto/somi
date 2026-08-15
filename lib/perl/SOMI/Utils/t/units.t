use Test::More tests => 22;

BEGIN { use_ok('SOMI::Utils::Units') }

#########################

my @data = (
    [ '128', '',  '128' ],
    [ '128', 'b', '128' ],
    [ '128', 'K', '131072' ],
    [ '128', 'M', '134217728' ],
    [ '128', 'G', '137438953472' ],
    [ '128', 'T', '140737488355328' ],
);

foreach my $d (@data) {
    my $c = $d->[1];

    if ( length($c) == 0 ) {
        ok( SOMI::Utils::Units::parseSize( $d->[0] ) eq $d->[2] );
    }
    else {
        ok( SOMI::Utils::Units::parseSize( $d->[0] . lc($c) ) eq $d->[2] );
        ok( SOMI::Utils::Units::parseSize( $d->[0] . ' ' . lc($c) ) eq $d->[2] );
        ok( SOMI::Utils::Units::parseSize( $d->[0] . uc($c) ) eq $d->[2] );
        ok( SOMI::Utils::Units::parseSize( $d->[0] . ' ' . uc($c) ) eq $d->[2] );
    }
}
