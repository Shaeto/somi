use Test::More tests => 9;
BEGIN { use_ok('SOMI::Utils::Config') }

use File::Temp qw/ tempfile tempdir /;

#########################

# allocate temp file
my ($fh, $tmpfilename) = tempfile(UNLINK => 0);
ok(-f $tmpfilename);
close($fh);
my $c = SOMI::Utils::Config->new($tmpfilename);
ok ($c);
$c->config->{ hello } = 'world!';
$c->config->{ dicom } = 'systems';
my ($code, $msg) = $c->write;
ok($code);
$c = undef;

my $d = SOMI::Utils::Config->load($tmpfilename);
ok($d);
ok($d->config('hello') eq 'world!');
ok($d->config('dicom') eq 'systems');

# remove tmp file
ok (unlink($tmpfilename));

ok(! SOMI::Utils::Config->load('cblbnrjirfyfjrytcvjnhbndleiecnhfiyjvyt!') );
