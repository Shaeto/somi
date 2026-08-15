use Test::More tests => 6;
BEGIN { use_ok('SOMI::Utils::Parser') }

#########################

my $h = SOMI::Utils::Parser::alist_to_hash('0|commited=123456|test=13');
ok( $h, 'parse alist style' );
ok( $h->{''} == 0 );
ok( $h->{'commited'} == 123456 );
ok( $h->{'test'} == 13 );
$h = alist_to_hash('0|commited=123456|test=13');
ok( $h->{'test'} == 13 );
