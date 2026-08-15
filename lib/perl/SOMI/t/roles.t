use strict;
use warnings;

use Test::More;

my $tests => 0;

BEGIN { use_ok('SOMI::Roles'); }

my $roles = SOMI::Roles->new([ 'somi.write', 'somi:test.read', 'somi2.read', 'somi2:test.write' ]);
ok($roles);
ok($roles->has('somi:test'));
ok($roles->has('somi2:test'));
ok($roles->canAny('somi:test:far:far:away'));
ok($roles->canAny('somi2:test:near:near:place'));
ok($roles->canRead('somi:test:far:far:away'));
ok($roles->canRead('somi2:test:near:near:place'));
ok($roles->canWrite('somi:test:far:far:away'));
ok($roles->canRead('somi2:test:near:near:place'));
ok($roles->canWrite('somi2:test:near:near:place'));
ok($roles->canRead('somi2:test2:1:2:3'));
ok(!$roles->canWrite('somi2:test2:1:2:3'));
ok($roles->allows('somi:test.write'));
ok($roles->allows('somi2:test.write'));

ok(SOMI::Roles->new("openid profile email somi:identity:user:3.write somi:app:change_password")->has("somi:app:change_password"));

done_testing();
