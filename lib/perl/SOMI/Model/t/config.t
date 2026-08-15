use Test::More tests => 3;

BEGIN {
 use_ok('SOMI::Model::Storages');
}

#########################

my $x = SOMI::Model::Storages::load_storage();
ok( $x, 'open storage' );

ok( defined $x->howLongKeepStudies );

diag( $x->howLongKeepOrders );
diag( $x->howLongKeepHL7 );
diag( $x->uid );
