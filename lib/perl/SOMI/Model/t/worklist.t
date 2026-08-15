use Test::More tests => 3;

use SOMI::Lib;

BEGIN { use_ok('SOMI::Model::Worklist') }

#########################

my $w = SOMI::Model::Worklist->new('default');
ok( $w, 'open worklist' );

my ($orders, $code, $msg) = $w->find_order;
ok( ref($orders) eq 'ARRAY', 'request orders');

#for (my $i = 0; $i < scalar(@{$orders}); $i++) {
#    diag($orders->[$i]->toString());
#}
