use Test::More tests => 2;

use strict;
use warnings;

BEGIN { use_ok('SOMI::Utils::Password') }

my $pwd = SOMI::Utils::Password::generate(13);
ok(defined($pwd) && length($pwd) == 13);

diag($pwd);
