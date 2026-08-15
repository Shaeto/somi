use Test::More tests => 5;
BEGIN { use_ok('SOMI::Hash') };

my $h = SuperFastHash('Hello World!');
diag("SuperFastHash('Hello World!') = " . $h);

ok($h == 0x69c8643c);
ok(SuperFastHash('SOMI') == 3478375124);

my $h64 = SOMI::Hash::xxHash64_hex('Hello World!');
diag("xxHash64('Hello World!') = " . $h64);
ok($h64 eq 'A52B286A3E7F4D91');

my $h128 = SOMI::Hash::xxHash128_hex('Hello World!');
diag("xxHash128('Hello World!') = " . $h128);
ok($h128 eq 'BBCE2257F0CEC895F56F7A348BED5898');