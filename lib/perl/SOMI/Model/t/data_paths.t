use Test::More;
BEGIN { use_ok('SOMI::Model::Storages') };
use File::Temp qw/ tempfile tempdir /;

my $tests = 0;

my $s = SOMI::Model::Storages::load_storage();
ok($s, 'open default storage');

my $studies = $s->studies;

for my $suid ( @{$studies} ) {
    my $study = $s->study($suid);

    next unless $study;

    ok($study->dcm_path, "validate study dcm path");
    ok($study->dsi_path, "validate study dsi path");

    ok($study->series(0)->dcm_path, "validate series dcm path");
    ok($study->series(0)->dsi_path, "validate series dsi path");

    last;
}

done_testing();
