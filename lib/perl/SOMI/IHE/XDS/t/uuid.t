use strict;
use warnings;

use Test::More;

my $tests => 0;

BEGIN { use_ok('SOMI::IHE::XDS::UUID'); }

ok(SOMI::IHE::XDS::UUID::xds_uuid('XDSSubmissionSet.patientId') eq 'urn:uuid:6b5aea1a-874d-4603-a4bc-96a0a7b38446');
ok(SOMI::IHE::XDS::UUID::xds_name('urn:uuid:6b5aea1a-874d-4603-a4bc-96a0a7b38446') eq 'XDSSubmissionSet.patientId');

done_testing();
