# Before `make install' is performed this script should be runnable with
# `make test'. After `make install' it should work as `perl SOMI-Dicom.t'

#########################

# change 'tests => 4' to 'tests => last_test_to_print';

use Test::More tests => 14;
BEGIN { use_ok('SOMI::Dsi::Dataset') };

#########################

# Insert your test code below, the Test::More module is use()ed here so read
# its man page ( perldoc Test::More ) for help writing this test script.

my $x = new SOMI::Dsi::Dataset();
ok($x);

ok (!$x->is_ok);

ok($x->open('t/test.dsi'));

ok ($x->is_ok);

my $tag = $x->get(0x0028,0x1054);
ok($tag);
ok($tag->getValue eq 'US');

$tag = $x->get('Modality');
ok($tag);
ok($tag->getValue eq 'MR');
ok($tag->VR eq 'CS');

ok($x->card == 80);
ok($x->cardStr == 1);

ok($x->getValueDef('test', 'TheFakeField') eq 'test');

ok($x->getValueDef('test', 0x0010, 0x0010) eq 'TEST^PATIENT');
