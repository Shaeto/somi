use Test::More tests => 8;

use strict;
use warnings;

BEGIN { use_ok('SOMI::Utils::Stash') }

use File::Temp qw/ tempfile tempdir /;
use Data::Dumper;

#########################

my $tempdir = tempdir( 'unit.stash.t.XXXXXX', TMPDIR => 1, CLEANUP => 1);
ok($tempdir && -d $tempdir, "create tmp dir $tempdir");
my $fpath = $tempdir . '/test1.json';

my %hash;

tie %hash, 'SOMI::Utils::Stash', $fpath;

$hash{test} = 1;
$hash{test2} = [1, 2, 3, 4];
$hash{test3} = { 'hello' => 'world!' };

untie %hash;

my %hash2;

tie %hash2, 'SOMI::Utils::Stash', $fpath;

ok($hash2{test} == 1);
ok(scalar(@{$hash2{test2}}) == 4);
ok(exists $hash2{test3} && exists $hash2{test3}->{'hello'} && $hash2{test3}->{'hello'} eq 'world!');

my %hash3;

tie %hash3, 'SOMI::Utils::Stash', $fpath . '2';
my $rhash = \%hash3;

$rhash->{test} = 1;
$rhash->{test2} = [1, 2, 3, 4];
$rhash->{test3} = { 'hello' => 'world!' };

untie %{$rhash};

my %hash4;
tie %hash4, 'SOMI::Utils::Stash', $fpath . '2';

ok($hash4{test} == 1);
ok(scalar(@{$hash4{test2}}) == 4);
ok(exists $hash4{test3} && exists $hash4{test3}->{'hello'} && $hash4{test3}->{'hello'} eq 'world!');
