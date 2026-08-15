# Before `make install' is performed this script should be runnable with
# `make test'. After `make install' it should work as `perl SOMI-Dicom.t'

#########################

# change 'tests => 4' to 'tests => last_test_to_print';

use Test::More tests => 7;
BEGIN { use_ok('SOMI::Dsi::Dataset') };

my $builder = Test::More->builder;
binmode $builder->output,         ":utf8";
binmode $builder->failure_output, ":utf8";
binmode $builder->todo_output,    ":utf8";

#########################

# Insert your test code below, the Test::More module is use()ed here so read
# its man page ( perldoc Test::More ) for help writing this test script.

my $x = new SOMI::Dsi::Dataset();
ok($x);

ok (!$x->is_ok);

ok($x->open('t/test2.dsi'));

ok ($x->is_ok);

ok($x->getValueDef({ def => 'test', encode => 1 }, 0x0010, 0x0020) eq 'SCSARAB');

my $pn = $x->getValueDef({ def => 'test', encode => 1 }, 0x0010, 0x0010);

use utf8;

my $vpn = "قباني^لنزار";

diag("\ns1, " . (utf8::is_utf8($pn) ? "yes" : "no") . ":$pn");
diag("\ns2, " . (utf8::is_utf8($vpn) ? "yes" : "no") . ":$vpn");
diag("\nпривет");
diag("\nقباني^لنزار");

ok($pn && $pn eq $vpn);

my $s = sprintf("%vx, %vx", $pn, $vpn);
diag($s);
