use strict;
use warnings;

#########################

use Test::More tests => 14;
use JSON;

BEGIN { use_ok('SOMI::Dicom') };

#########################

# Insert your test code below, the Test::More module is use()ed here so read
# its man page ( perldoc Test::More ) for help writing this test script.

my $x = new SOMI::Dicom::DcmFile('t/test.dcm');
ok($x);

my $j = $x->toJSON({ printMetaInfo => 0, minBulkDataSize => 1, bulkURI => 'hello://world?'});
ok($j);

my $json = decode_json $j;
ok(!exists($json->{ '00020013' }));
ok($json->{ '00100010' }->{ 'Value' }->[ 0 ]->{ 'Alphabetic' } eq 'TEST^PATIENT');
ok($json->{ '00400275' }->{ 'Value' }->[ 0 ]->{ '00401001' }->{ 'Value' }->[0] eq '42749637');
ok($json->{ '00080020' }->{ 'vr' } eq 'DA');
ok($json->{ '7FE00010' }->{'BulkDataURI'} eq 'hello://world?%287FE0%2C0010%29');

$j = $x->toJSON({ printMetaInfo => 1, minBulkDataSize => 256 });
ok($j);

$json = decode_json $j;
ok($json->{ '00020013' }->{ 'Value' }->[ 0 ] eq 'NS_SOMI_450369');
ok(exists($json->{ '7FE00010' }) && !exists($json->{ '7FE00010' }->{'BulkDataURI'}));
ok(exists($json->{ '7FE00010' }) && exists($json->{ '7FE00010' }->{'InlineBinary'}) && $json->{ '7FE00010' }->{ 'vr' } eq 'OW');

$j = $x->dataset->toJSON({ pinlineData => 1, minBulkDataSize => 256 });
ok($j);
$json = decode_json $j;
ok(exists($json->{ '7FE00010' }) && exists($json->{ '7FE00010' }->{'InlineBinary'}) && $json->{ '7FE00010' }->{ 'vr' } eq 'OW');
