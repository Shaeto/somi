use strict;
use warnings;

#########################

# change 'tests => 4' to 'tests => last_test_to_print';

use Test::More tests => 8;
BEGIN { use_ok('SOMI::Dicom') };

#########################

# Insert your test code below, the Test::More module is use()ed here so read
# its man page ( perldoc Test::More ) for help writing this test script.

my $x = new SOMI::Dicom::DcmFile();
ok($x);
ok (!$x->is_ok);

ok($x->open('t/test.dcm'));
ok ($x->is_ok);

my $d = $x->dataset;
ok($d);

my $e = $d->find('(0008,103e)');
ok($e);

ok($e->length == 56);
