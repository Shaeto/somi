use strict;
use warnings;

use Test::More tests => 5;
BEGIN { use_ok('SOMI::Dicom') };

my $x = new SOMI::Dicom::DcmFile('t/test.dcm');
ok($x, "open dicom file");

my $d = $x->dataset;
ok($d, "get dataset");

my ($center, $width) = $d->getVOIWindow();

ok(defined($center) && defined($width));
#diag("voi1 center=$center width=$width");

($center, $width) = $d->getVOIWindow(1);

ok(defined($center) && defined($width));
#diag("voi2 center=$center width=$width");
