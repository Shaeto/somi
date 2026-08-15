use strict;
use warnings;

#########################

# change 'tests => 4' to 'tests => last_test_to_print';

use File::Temp qw/ tempfile tempdir /;
use Test::More tests => 62;
BEGIN { use_ok('SOMI::Dicom::DcmFile') };

#########################

my $x = SOMI::Dicom::DcmFile->new();
ok($x);

# open MISSING dcm file, testing return condition
my ($sr, $smsg) = $x->open('t/testXXX.dcm');
ok(!$sr && $smsg && length($smsg));
#diag("dicom open msg = $smsg");

# open dcm file
ok($x->open('t/test.dcm'));
# get main data set
my $dset = $x->dataset();
ok($dset);

# check number of elements
my $num = $dset->card();
ok($num > 0);

# check exists
ok($dset->exists('PatientName'));
ok($dset->exists(0x0010, 0x0020));
ok(!$dset->exists(0x0010, 0x0025));

# get first element
my $e = $dset->get(0);
ok($e);

# check element multiplicy
ok($e->vm == 1);

# get element tag name
ok($e->tagName eq 'SpecificCharacterSet');

# check element value
ok($e->getValue eq 'ISO_IR 100');

# now get by tag
$e = $dset->get(0x28,0x4);
ok($e);

ok($e->group == 0x28);
ok($e->element == 0x4);

# check element multiplicy
ok($e->vm == 1);

# get element tag name
ok($e->tagName eq 'PhotometricInterpretation');

# check element value
ok($e->getValue eq 'MONOCHROME2');

# now get by tag name
$e = $dset->get('PhotometricInterpretation');
ok($e);

# check element multiplicy
ok($e->vm == 1);

# get element tag name
ok($e->tagName eq 'PhotometricInterpretation');

# check element value
ok($e->getValue eq 'MONOCHROME2');

# test remove by tag
ok($dset->remove(0x28,0x4));

$num--;
ok($dset->card == $num);

# test remove by tag name
ok($dset->remove('InPlanePhaseEncodingDirection'));

$num--;
ok($dset->card == $num);

# check VR
$e = $dset->get('ReconstructionDiameter');
ok($e);
ok($e->VR eq 'DS');

$e = $dset->get('SOPClassUID');
ok($e);
ok($e->VR eq 'UI');

# ok now sequences
$e = $dset->get(0x0040,0x0275);
ok($e);
ok($e->VR eq 'SQ');

# number of subitems
ok($e->card == 1);

# get first item
my $i = $e->get(0);
ok($i);
ok($i->card == 2);
$e = $i->get(0x0040,0x1001);
ok($e);
ok($e->vm == 1);
ok($e->VR eq 'SH');
ok($e->getValue eq '42749637');
ok($e->tagName eq 'RequestedProcedureID');

# try to remove item
$e = $dset->get(0x0040,0x0275);
ok($e);
ok($e->VR eq 'SQ');
ok($e->card == 1);
ok($e->remove(0));
ok($e->card == 0);

# now remove sequence !
$dset->remove('RequestAttributesSequence');
$num--;
ok($dset->card == $num);

# test metainfo
$dset = $x->metainfo;
ok($e);
$e = $dset->get(0x0002, 0x0013);
ok($e);
ok($e->getValue eq 'NS_SOMI_450369');

# check dicom file saving
my $fh = File::Temp->new();
my $test_file = $fh->filename;
ok($x->save($test_file), 'save dicom file');
my $y = new SOMI::Dicom::DcmFile();
ok($y);
# open dcm file
ok($y->open($test_file));

# get main data set
my $dset2 = $y->dataset();
ok($dset2);

# check number of elements
my $num2 = $dset2->card();
ok($num2 > 0);

# check write dataset
$fh = File::Temp->new();
$test_file = $fh->filename;
ok($dset2->save($test_file), 'save dicom dataset');

# check read dataset
my $dset3 = new SOMI::Dicom::Dataset;
ok($dset3);
ok($dset3->open($test_file));
ok($dset3->card > 0);

# test DcmFile ::remove()
undef $x;
$x = SOMI::Dicom::DcmFile->new();
ok($x);
ok($x->open('t/test.dcm'));
ok(defined($x->remove('RequestAttributesSequence[0].RequestedProcedureID')));
