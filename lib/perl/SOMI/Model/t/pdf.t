use Test::More;

my $tests = 0;

BEGIN { use_ok('SOMI::Model::Storages') }

#########################

my $x = SOMI::Model::Storages::load_storage();
ok( $x, 'open storage' );

my $studies = $x->studies;

ok( $studies, 'get studies' );

my $study = $x->study($studies->[0]);

ok($study);

$study->series(0)->object(0)->is_pdf;
$study->series(0)->object(0)->doc;

done_testing();
