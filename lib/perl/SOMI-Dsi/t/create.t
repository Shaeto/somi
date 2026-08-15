use Test::More tests => 11;
BEGIN { use_ok('SOMI::Dsi::Dataset') };

my $x = new SOMI::Dsi::Dataset();
ok($x);

ok (!$x->is_ok);

ok($x->create);

ok ($x->is_ok);

ok($x->set(0x0028, 0x1054, 'Hello World!'));

my $tag = $x->get(0x0028,0x1054);
ok($tag);
ok($tag->getValue eq 'Hello World!');

ok($x->set('RequestAttributesSequence[0].ScheduledProcedureStepID', '29992361'));
$tag = $x->find('RequestAttributesSequence[0].ScheduledProcedureStepID');
ok($tag);
ok($tag->getValue eq '29992361');
