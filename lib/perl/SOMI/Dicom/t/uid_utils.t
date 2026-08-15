use Test::More;

my $tests = 0;

BEGIN {
 use_ok('SOMI::Dicom::UID::Utils');
}

ok(SOMI::Dicom::UID::Utils::compare('1.2.840.10008.5.1.4.1.1.11.12', '1.2.840.10008.5.1.4.1.1.11.12') == 0);
ok(SOMI::Dicom::UID::Utils::compare('1.2.840.10008.5.1.4.1.1.11.12', '1.2.840.10008.5.1.4.1.1.104.2') < 0);
ok(SOMI::Dicom::UID::Utils::compare('1.2.840.10008.5.1.4.1.1.104.2', '1.2.840.10008.5.1.4.1.1.11.12') > 0);

done_testing();
