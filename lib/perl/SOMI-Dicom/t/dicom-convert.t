use strict;
use warnings;

#########################

use File::Temp qw/ tempfile tempdir /;
use Test::More tests => 8;

BEGIN { use_ok('SOMI::Dicom::DcmFile') };

#########################

my $x = SOMI::Dicom::DcmFile->new();
ok($x);

# open dcm file
ok($x->open('t/test.dcm'));
# get main data set
my $dset = $x->dataset();
ok($dset);

my $filename = "/tmp/dicom-convert-lsl-$$.dcm";
ok($x->convert($filename, '1.2.840.10008.1.2.4.80'), "JPEG-LSL conversion");

ok(-s $filename, "check JPEG-LSL result file");
unlink $filename if -f $filename;

$filename = "/tmp/dicom-convert-lossy-$$.dcm";
ok($x->convert($filename, '1.2.840.10008.1.2.4.81'), "JPEG-LSL Near Lossless conversion");

ok(-s $filename, "check JPEG-LSL Near Lossless result file size");
unlink $filename if -f $filename;
