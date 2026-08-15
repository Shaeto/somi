# Before `make install' is performed this script should be runnable with
# `make test'. After `make install' it should work as `perl SOMI-Dicom.t'

#########################

# change 'tests => 4' to 'tests => last_test_to_print';

use Test::More tests => 26;
BEGIN { use_ok('SOMI::Dsi::Dataset') };

#########################

# Insert your test code below, the Test::More module is use()ed here so read
# its man page ( perldoc Test::More ) for help writing this test script.

my $x = new SOMI::Dsi::Dataset();
ok($x);

ok($x->open('t/test.dsi'));
ok($x->is_ok);

my $sq1 = $x->get('RequestAttributesSequence');
ok($sq1);

#diag("is leaf = " . $sq1->isLeaf);
ok($sq1->isLeaf == 0);

#diag("card = " . $sq1->card);
ok($sq1->card == 1);

my $y = $sq1->get(0);
ok($y);
my $e = $y->get('ScheduledProcedureStepID');
ok($e);
ok($e->getValue eq '29992361');

$sq1 = $x->getStr('sq1');
ok($sq1);
ok(!$sq1->isLeaf);
ok($sq1->cardStr == 1);

my $sq2 = $sq1->getStr('sq2');
ok($sq2);
ok(!$sq2->isLeaf);
ok($sq2->cardStr == 4);

ok($sq2->getStr('int')->getValue eq '123');
ok($sq2->getStr('char')->getValue eq 'test string');
ok($sq2->getStr('int64')->getValue eq '1234567890123');
ok($sq2->getStr('int')->getValue == 123);
ok($sq2->getStr('double')->getValue eq '123.321');
#diag($sq2->getStr('double')->getValue);
ok($sq2->getStr('double')->getValue == 123.321);

ok($sq2->getName eq 'sq2');

my $find_el = $x->find("(0040,0275)[0].(0040,1001)");
ok($find_el);
ok($find_el->getValue eq "42749637");

ok($x->getValueDef('', '(0040,0275)[0].(0040,1001)') eq '42749637');
