use Test::More;
BEGIN { use_ok('SOMI::Model::Storages') };
use File::Temp qw/ tempfile tempdir /;

my $tests = 0;

my $x = SOMI::Model::Storages->new();
ok($x, 'open storage');
diag( "found " . $x->num . " storages");

for (my $i=0; $i < $x->num; $i++) {
  my $s = $x->storage($i);
  ok($s, "get storage $i");

#  ok($s->config);
  ok($s->uid);

  diag( "found storage " . $s->name . " [" . $s->uid . ", " . $s->type . "]");
  diag( "      base " . $s->basedir );
  diag( "      dsi  " . $s->dsi_path );
  diag( "      dcm  " . $s->dcm_path );
  $s->type('hello');
}

my ($fh, $xmlname) = tempfile(UNLINK => 1);

ok($x->write_config($xmlname));
ok(-s $xmlname);
unlink($xmlname) if -f $xmlname;

done_testing();
