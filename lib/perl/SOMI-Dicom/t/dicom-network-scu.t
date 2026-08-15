use strict;
use warnings;

use Test::More tests => 2;
BEGIN { use_ok('SOMI::Dicom::Network::SCU') };

my $x = SOMI::Dicom::Network::SCU->new();
ok($x);

# TODO: этот код требует предварительного запуска тестового сервиса
if (0) {
my ($res, $code, $msg) = $x->open("dicom:///somi", 'dicom://localhost:104/somi', 30, 16384);
ok($res == 1 && $code == 0 && $msg eq '', 'check scu::open');
($res, $code, $msg) = $x->createAssociation;
ok($res == 1);
($res, $code, $msg) = $x->addPresentationContext("1.2.840.10008.5.1.4.1.1.4", ["1.2.840.10008.1.2.1"]);
ok($res == 1);

($code, $msg) = $x->getLastStatusCode;
ok($code == 0x0000);
}

#$x->requestAssociation;
#$x->storeFile('t/test.dcm');
