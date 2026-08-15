use strict;
use warnings;

use Test::More tests => 7;

BEGIN { use_ok('SOMI::Devel::Profiler'); }

my $p = SOMI::Devel::Profiler->new();
ok($p);

ok($p->mark('secwork'));

ok($p->did('hello'));
ok($p->did('secwork', 'task1'));
ok($p->did('world'));
ok($p->did('secwork', 'task2'));

my $s = $p->logline;

diag($p->logline);
