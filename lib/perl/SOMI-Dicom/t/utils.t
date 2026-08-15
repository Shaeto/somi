use strict;
use warnings;

use Test::More tests => 3;
BEGIN { use_ok('SOMI::Dicom') };

use lib '..';
use SOMI::Dicom::UID;

ok(SOMI::Dicom::isImageSOPClassUID(SOMI::Dicom::UID::UID_EnhancedMRColorImageStorage));
ok(!SOMI::Dicom::isImageSOPClassUID(SOMI::Dicom::UID::UID_ExtensibleSRStorage));
