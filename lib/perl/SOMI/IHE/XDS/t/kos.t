use strict;
use warnings;

use Test::More;

my $tests => 0;

BEGIN { use_ok('SOMI::IHE::XDS::KOS'); }

use Mojo::URL;

use SOMI::Model::Storages;

my $storage_name = 'default';
my $storage      = SOMI::Model::Storages::load_storage($storage_name);
ok( $storage,      "open storage $storage_name" );

my $studies = $storage->studies;
ok( $studies, 'get studies' );

ok( scalar(@{$studies}), "at least one study is available" );

my $study = $storage->study($studies->[0]);
ok( $study, "get first available study" );

my $kos = SOMI::IHE::XDS::KOS->new;
ok($kos);

ok( $kos->create($study, Mojo::URL->new('https://172.16.2.1')) );
ok( $kos->manifest );

ok(ref $kos->manifest eq 'SOMI::Dicom::DcmFile');

# todo: add KOS validation
ok($kos->store);

done_testing();
