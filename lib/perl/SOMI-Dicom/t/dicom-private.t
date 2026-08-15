use strict;
use warnings;

#########################

use Test::More tests => 17;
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

ok($x->dataset->set(0x7D73, 0x0010, 'LO', 'NS SOMI'));

ok($x->set('SomiFindStorageName', 'hello world!'));
$e = $x->dataset->find('SomiFindStorageName');
ok($e);
ok($e->getValue eq 'hello world!');

ok($x->set('SomiFindSequence[0].(7D73,0010)', ''));

ok($x->dataset->get(0x7D73, 0x1001)->get(0)->set(0x7D73, 0x0010, 'LO', 'NS SOMI'));

ok($x->set('SomiFindSequence[0].SomiFindOffsetPosition', 100));
$e = $x->dataset->find('SomiFindSequence[0].SomiFindOffsetPosition');
ok($e);
ok($e->getValue == 100);
