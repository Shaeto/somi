use strict;
use warnings;

use Test::More tests => 17;
BEGIN { use_ok('SOMI::Dicom') };

my $x = new SOMI::Dicom::DcmFile('t/test.dcm');
ok($x);

my $d = $x->dataset;
ok($d);

my $x2 = SOMI::Dicom::DcmFile->new();
ok($x2);
ok($x2->create);
ok($x2->is_ok);

my $d2 = $x2->dataset;
ok($d2);

ok($d2->copy('RequestAttributesSequence', $d, ''));

my $e = $d2->find('(0040,0275)[0].(0040,1001)');
ok($e);
ok($e->getValue eq "42749637");

$e = $d2->find('RequestAttributesSequence[0].ScheduledProcedureStepID');
ok($e);
ok($e->getValue eq "29992361");

my $ee = $d2->remove('RequestAttributesSequence[0].ScheduledProcedureStepID');
ok($ee);
ok(!defined($d2->find('RequestAttributesSequence[0].ScheduledProcedureStepID')));

ok($d2->copy('RequestAttributesSequence', $d, 'RequestAttributesSequence[1]'));

$e = $d2->find('RequestAttributesSequence[1].RequestAttributesSequence[0].ScheduledProcedureStepID');
ok($e);
ok($e->getValue eq "29992361");
