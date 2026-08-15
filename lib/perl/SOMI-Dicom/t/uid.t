use strict;
use warnings;

use Test::More tests => 5;
BEGIN { use_ok('SOMI::Dicom') };

my $uid = SOMI::Dicom::newUid();
ok($uid);
#diag($uid);

$uid = SOMI::Dicom::newUid("0123456789");
#diag($uid);
ok($uid && $uid =~ /0123456789/);

ok(SOMI::Dicom::uidToFileName('1.2.3../../../etc/passwd') eq '1.2.3..%2F..%2F..%2Fetc%2Fpasswd');
ok(SOMI::Dicom::fileNameToUid('1.2.3..%2F..%2F..%2Fetc%2Fpasswd') eq '1.2.3../../../etc/passwd');
