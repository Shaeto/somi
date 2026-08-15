use Test::More tests => 13;

BEGIN { use_ok('SOMI::Model::Storages') }

my $x = SOMI::Model::Storages::load_storage();
ok( $x, 'open storage' );

my $studies = $x->studies;
ok( $studies, 'get studies' );

ok( $studies && scalar( @{$studies} ) );

diag( scalar( @{$studies} ) . ' studies' );

my $s = $x->study( $studies->[0] );
ok($s);

diag( "hah " . $s->dsi->get( 0x0020, 0x000d )->getValue );

# first variant of call
my $su = $s->find_field_value( 0x0020, 0x000d );
ok( defined($su) && length($su), "find test field" );

# second variant of call
my $ss = $s->find_field_value( [ 0x0020, 0x000e ] );
ok( defined($ss) && length($ss), "find test field 2" );

# third variant of call
ok( $s->find_field_value('StudyInstanceUID') eq $su );

# 5th variant of call
ok( $s->find_field_value( 'StudyInstanceUID', 'SeriesInstanceUID' ) eq $su );

# 6th variant of call
ok( $s->find_field_value( [ 0x0003, 0x7777 ], 'SeriesInstanceUID' ) eq $ss );

ok( $s->find_field_value( [ 0x0020, 0x000d ], 'SeriesInstanceUID' ) eq $su );

ok( $s->find_field_value( '(0020,000e)' ) eq $ss );

ok( $s->find_field_value( '(0020,000d)', 'SeriesInstanceUID' ) eq $su );
