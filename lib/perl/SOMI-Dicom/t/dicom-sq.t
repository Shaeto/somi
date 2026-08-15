use strict;
use warnings;

#########################

# change 'tests => 4' to 'tests => last_test_to_print';

use Test::More tests => 11;
BEGIN { use_ok('SOMI::Dicom') };

#########################

# Insert your test code below, the Test::More module is use()ed here so read
# its man page ( perldoc Test::More ) for help writing this test script.

my $x = new SOMI::Dicom::DcmFile('t/test.dcm');
ok($x);

my $d = $x->dataset;
ok($d);

my $e = $d->find('(0040,0275)[0].(0040,1001)');
ok($e);
ok($e->getValue eq "42749637");

$e = $d->find('RequestAttributesSequence[0].ScheduledProcedureStepID');
ok($e);
ok($e->getValue eq "29992361");

ok($d->getValueDef('', 'RequestAttributesSequence[0].ScheduledProcedureStepID') eq "29992361");
ok($d->getValueDef('', '(0040,0275)[0].(0040,1001)') eq "42749637");

my $ee = $d->remove('RequestAttributesSequence[0].ScheduledProcedureStepID');
ok($ee);
ok(!defined($d->find('RequestAttributesSequence[0].ScheduledProcedureStepID')));
