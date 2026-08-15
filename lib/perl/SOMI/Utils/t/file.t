use Test::More tests => 2;

BEGIN { use_ok('SOMI::Utils::File') }

#########################

my $t = SOMI::Utils::File::get_text('/etc/issue');
ok(defined($t) && length($t));
