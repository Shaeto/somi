use Test::More tests => 13;

use strict;
use warnings;

BEGIN { use_ok('SOMI::Utils::SafeWriter') }

#########################

my $test_file = '/tmp/safewriter.test.conf';

my $sw = SOMI::Utils::SafeWriter->new($test_file);
ok(defined($sw), "create object");

my ($s, $msg);

# first validate wrong sequences
($s, $msg) = $sw->write;
ok(!$s, "call write before create");

($s, $msg) = $sw->commit;
ok(!$s, "call commit before create");
ok(! -f $test_file, "nothing left on disk");

# create empty file
($s, $msg) = $sw->create;
ok($s, "create file");

($s, $msg) = $sw->commit;
ok($s, "commit empty file");

ok(-f $test_file && -s $test_file == 0, "check file is empty");

ok(unlink($test_file), "remove test file");

# create filled file
($s, $msg) = $sw->create;
ok($s, "create file");

($s, $msg) = $sw->write("Hello \"$test_file\" World!");

($s, $msg) = $sw->commit;
ok($s, "commit empty file");

ok(-f $test_file && -s $test_file > 0, "check file is not empty");

ok(unlink($test_file), "remove test file");
