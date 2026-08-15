use strict;
use warnings;

#########################

# change 'tests => 4' to 'tests => last_test_to_print';

use Test::More tests => 32;
BEGIN { use_ok('SOMI::Dicom') };

#########################

# Insert your test code below, the Test::More module is use()ed here so read
# its man page ( perldoc Test::More ) for help writing this test script.

my $x = SOMI::Dicom::DcmFile->new();
ok($x);
ok (!$x->is_ok);

# create little endian OW pixels
ok($x->create());
ok ($x->is_ok);

ok($x->set('(0010,0010)', 'DICOM^CREATE'));

ok($x->dataset->setPixelData('PixelData', "1.2.840.10008.1.2.1", "OW", "        "));
my $e = $x->dataset->find('PixelData');
ok($e);
ok($e->length == 8);
ok($e->VR eq 'OW', "VR " . $e->VR . " != OW");
ok($x->dataset->currentXfer eq "1.2.840.10008.1.2.1");
my $filename = "/tmp/dicom-create-$$.dcm";

ok($x->save($filename));
ok(-s $filename);
unlink($filename);

# create little endian OB pixels
ok($x->create());
ok ($x->is_ok);

ok($x->set('(0010,0010)', 'DICOM^CREATE'));

ok($x->dataset->setPixelData('PixelData', "1.2.840.10008.1.2.1", "OB", "----"));
$e = $x->dataset->find('PixelData');
ok($e);
ok($e->length == 4);
ok($e->VR eq 'OB', "VR " . $e->VR . " != OB");
ok($x->dataset->currentXfer eq "1.2.840.10008.1.2.1");

$filename = "/tmp/dicom-create-$$.dcm";

ok($x->save($filename));
ok(-s $filename);
unlink($filename);

# create MPEG-4 High Profile 4.1 OB pixels
ok($x->create());
ok ($x->is_ok);

ok($x->set('(0010,0010)', 'DICOM^CREATE'));

ok($x->dataset->setPixelData('PixelData', "1.2.840.10008.1.2.4.102", "OB", "----"));
$e = $x->dataset->find('PixelData');
ok($e);
# not applicable for Pixel SQ
# ok($e->length == 4);
ok($e->VR eq 'OB', "VR " . $e->VR . " != OB");
ok($x->dataset->currentXfer eq "1.2.840.10008.1.2.4.102");

$filename = "/tmp/dicom-create-$$.dcm";

ok($x->save($filename));
ok(-s $filename);
unlink($filename);
