use strict;
use warnings;

use Test::More;

my $tests => 0;

BEGIN { use_ok('SOMI::Untaint'); }

use SOMI::Const;

my @c = ( SOMI::Const::WEB_PATH, SOMI::Const::TMP_PATH, SOMI::Const::LOG_PATH );
foreach my $bc (@c) {
    ok( SOMI::Untaint::untaint_path( $bc . '/test1', $bc, 'X' ) ne 'X' );

    ok( !defined( SOMI::Untaint::untaint_path( $bc . '/../test1', $bc ) ) );
}

@c = ( SOMI::Const::WEB_PATH, \&SOMI::Untaint::untaint_web_path,
    SOMI::Const::TMP_PATH,     \&SOMI::Untaint::untaint_tmp_path,
    SOMI::Const::LOG_PATH,     \&SOMI::Untaint::untaint_log_path,
    SOMI::Const::VAR_LIB_PATH, \&SOMI::Untaint::untaint_varlib_path,
    SOMI::Const::VAR_PATH,     \&SOMI::Untaint::untaint_data_path
);

for ( my $i = 0 ; $i < scalar(@c) ; $i += 2 ) {
    my $bc = $c[$i];
    my $sr = $c[ $i + 1 ];

    ok( $sr->( $bc . '/test1', 'X' ) ne 'X' );
    ok( !defined( $sr->( $bc . '/../test1' ) ) );
}

done_testing();
