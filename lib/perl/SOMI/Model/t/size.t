use Test::More tests => 12;
BEGIN { use_ok('SOMI::Model::Storages') };

my $x = SOMI::Model::Storages::load_storage();
ok($x, 'open storage');

my $studies = $x->studies;
ok($studies, 'get studies');

ok($studies && scalar(@{$studies}));

diag(scalar (@{$studies}) . ' studies');

my $s = $x->study($studies->[0]);
ok($s);

ok($s->num);

diag($s->num . ' series');

ok($s->size);
ok($s->dicom_size);
diag($s->size . ' total bytes');
diag($s->dicom_size . ' dicom bytes');

my $serie = $s->series(0);
ok($serie);
ok($serie->num);
diag($serie->num . ' objects');

ok($serie->size);
ok($serie->dicom_size);
diag($serie->size . ' total bytes');
diag($serie->dicom_size . ' dicom bytes');
