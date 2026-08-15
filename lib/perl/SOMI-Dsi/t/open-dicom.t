use Test::More tests => 9;
BEGIN { use_ok('SOMI::Dsi::Dataset') };

my $x = new SOMI::Dsi::Dataset();
ok($x);

ok (!$x->is_ok);

ok($x->openDicom('t/test.dcm'));

ok ($x->is_ok);

my $tag = $x->get(0x0008,0x1010);
ok($tag);
ok($tag->getValue eq 'SOMI TEST');

my $tag = $x->get(0x0002,0x0013);
ok($tag);
ok($tag->getValue =~ /^NS_SOMI/);
