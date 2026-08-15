use utf8;
use Test::More tests => 8;

BEGIN { use_ok('SOMI::Utils::Path', qw(remove_tree encode_name decode_name)) }

#########################

my $test_path = "/tmp/test$$.unit";
ok(mkdir($test_path), "make test directory $test_path");
ok(mkdir("$test_path/1"), "make test directory $test_path/1");
ok(open(F, ">$test_path/1/2"), "create test file");
print F "Hello World!";
close(F);
ok(remove_tree($test_path), "remove test folder");
ok(! -d $test_path, "check dir $test_path is removed");

my ($path1, $path2) = ('\"\'../..\/..\..\etc\файл\file.dcm', '%5C%22%27..%2F..%5C%2F..%5C..%5Cetc%5C%D1%84%D0%B0%D0%B9%D0%BB%5Cfile.dcm');

ok(encode_name($path1) eq $path2);
ok(decode_name($path2) eq $path1);
