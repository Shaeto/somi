use Test::More tests => 19;

use Data::Dumper;

BEGIN {
 use_ok('SOMI::HL7::Address');
}

#########################

my $x = SOMI::HL7::Address->new('hl7://novoscript.ru:123');

ok( $x, 'new hl7 device object' );
ok( $x->scheme eq 'hl7', 'scheme');
ok( $x->host eq 'novoscript.ru', 'host');
ok( $x->port == 123, 'port');
ok( $x->url eq 'hl7://novoscript.ru:123', 'url');

$x = SOMI::HL7::Address->new('hl7s://somi.novoscript.ru:321/');

ok( $x, 'new hl7 device object' );
ok( $x->scheme eq 'hl7s', 'scheme');
ok( $x->host eq 'somi.novoscript.ru', 'host');
ok( $x->port == 321, 'port');

$x = SOMI::HL7::Address->new('hl7s://*');

ok( $x, 'new hl7 device object' );
ok( $x->scheme eq 'hl7s', 'scheme');
ok( $x->host eq '*', 'host');
ok( $x->port eq '', 'port');
ok( $x->url eq 'hl7s://*', 'url');

$x = SOMI::HL7::Address->new('*://*:*');

ok( $x, 'new hl7 device object' );
ok( $x->scheme eq '*', 'scheme');
ok( $x->host eq '*', 'host');
ok( $x->port eq '*', 'port');
