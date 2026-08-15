use strict;
use warnings;

#########################

# change 'tests => 4' to 'tests => last_test_to_print';

use Test::More tests => 25;
BEGIN { use_ok('SOMI::Dicom') };

#########################

# Insert your test code below, the Test::More module is use()ed here so read
# its man page ( perldoc Test::More ) for help writing this test script.

my $x = SOMI::Dicom::DcmFile->new();
ok($x);
ok (!$x->is_ok);

ok($x->create());
ok ($x->is_ok);

ok($x->set('(0010,0010)', 'DICOM^CREATE'));

my $e = $x->dataset->find('(0010,0010)');
ok($e);

my $str = $e->getValue;
ok($str eq "DICOM^CREATE");

ok($x->set('RequestAttributesSequence[0].ScheduledProcedureStepID', 2657485));
$e = $x->dataset->find('RequestAttributesSequence[0].ScheduledProcedureStepID');
ok($e);
ok($e->getValue eq "2657485");

my $filename = "/tmp/dicom-create-$$.dcm";

ok($x->save($filename));
ok(-s $filename);
unlink($filename);

$x = SOMI::Dicom::Dataset->new();
ok($x);
ok (!$x->is_ok);

ok($x->create());
ok ($x->is_ok);

ok($x->set('(0010,0010)', 'DICOM^CREATE'));

$e = $x->find('(0010,0010)');
ok($e);

$str = $e->getValue;
ok($str eq "DICOM^CREATE");

ok($x->set('RequestAttributesSequence[0].ScheduledProcedureStepID', 2657485));
$e = $x->find('RequestAttributesSequence[0].ScheduledProcedureStepID');
ok($e);
ok($e->getValue eq "2657485");

ok($x->save($filename));
ok(-s $filename);
unlink($filename);
