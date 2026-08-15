use Test::More tests => 11;

use Data::Dumper;

BEGIN {
 use_ok('SOMI::Dicom::Address');
}

#########################

my $x = SOMI::Dicom::Address->new('dicom://*/somi');

ok( $x, 'new dicom device object' );
ok( $x->scheme eq 'dicom', 'scheme');
ok( $x->ae eq 'somi', 'ae');
ok( $x->host eq '*', 'host');
ok( $x->port eq '', 'port');

$x = SOMI::Dicom::Address->new('dicoms://router.novoscript.ru:104/somi');

ok( $x, 'new dicom device object' );
ok( $x->scheme eq 'dicoms', 'scheme');
ok( $x->ae eq 'somi', 'ae');
ok( $x->host eq 'router.novoscript.ru', 'host');
ok( $x->port eq '104', 'port');
