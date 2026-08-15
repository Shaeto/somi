use strict;
use warnings;

#########################

# change 'tests => 4' to 'tests => last_test_to_print';

use Test::More tests => 13;
BEGIN { use_ok('SOMI::Dicom') };

#########################

# Insert your test code below, the Test::More module is use()ed here so read
# its man page ( perldoc Test::More ) for help writing this test script.

my $x = new SOMI::Dicom::DcmFile();
ok($x);
ok (!$x->is_ok);

ok($x->open('t/test.dcm'));
ok ($x->is_ok);

my $d = $x->dataset;
ok($d);

my $e = $d->find('(0010,0010)');
ok($e);

my $str = $e->getValue;
ok($str eq "TEST^PATIENT");

$x = new SOMI::Dicom::DcmFile('t/test-fail.dcm');
ok(!$x);

$x = new SOMI::Dicom::DcmFile('t/test.dcm');
ok($x->is_ok);

ok($x->metainfo->get('ImplementationVersionName')->getValue eq 'NS_SOMI_450369');

ok($x->dataset->getValueDef('test', 'TheFakeField') eq 'test');

ok($x->dataset->getValueDef('test', 0x0010, 0x0010) eq 'TEST^PATIENT');
