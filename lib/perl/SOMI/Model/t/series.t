use Test::More tests => 12;
BEGIN { use_ok('SOMI::Model::Storages') };
#BEGIN { use_ok('SOMI::Model::Study') };

#########################

my $x = SOMI::Model::Storages::load_storage();
ok($x, 'open storage');

my $studies = $x->studies;
ok($studies, 'get studies');

ok($studies && scalar($studies));

diag(scalar(@{$studies}) . ' studies');

my $s = $x->study($studies->[0]);

# number of series
ok($s->num);
diag("study " . $s->uid . ' has ' . $s->num . ' series');

ok($s->dcm);
ok($s->dcm->dataset->get('StudyInstanceUID')->getValue);
ok($s->dcm->dataset->get('StudyInstanceUID')->VR eq 'UI');

# get first series
my $series = $s->series(0);
ok($series);

ok($series->dcm);

#diag(explain $series);

# get first image
my $image = $series->object(0);
ok($image);

diag('DSI Patient Name ="' . $image->dsi->dataset->get('PatientName')->getValue . '"');
diag('Dicom Patient Name ="' . $image->dcm->dataset->get('PatientName')->getValue . '"');

ok($image->dsi->dataset->get('PatientName')->getValue eq $image->dcm->dataset->get('PatientName')->getValue);

diag('Image type = "' . join(',', @{$image->type}) . '"');
diag('Image num frames = ' . $image->num_frames);
