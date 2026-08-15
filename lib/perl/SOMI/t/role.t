use strict;
use warnings;

use Test::More;

my $tests => 0;

BEGIN { use_ok('SOMI::Role'); }

sub compare {
  my $a1 = shift;
  my $a2 = shift;

  return 0 unless scalar(@$a1) == scalar(@$a2);

  for(my $i = 0; $i < scalar(@$a1); $i++) {
    return 0 if $a1->[$i] ne $a2->[$i];
  }

  return 1;
}

{
  my $role0 = SOMI::Role->new('somi:test.write');
  ok($role0);
  ok($role0->scope->stringify eq 'somi:test');
  ok($role0->permission eq 'write');
}

{
  my $role0 = SOMI::Role->new('somi:test', 'write');
  ok($role0);
  ok($role0->scope->stringify eq 'somi:test');
  ok($role0->permission eq 'write');
}

{
  my $role0 = SOMI::Role->new(SOMI::Role->new('somi:test', 'write'));
  ok($role0);
  ok($role0->scope->stringify eq 'somi:test');
  ok($role0->permission eq 'write');
}

my $role0 = SOMI::Role->new(SOMI::Scope->new('somi:test'), 'write');
ok($role0);
ok($role0->scope->stringify eq 'somi:test');
ok($role0->permission eq 'write');

my $role1 = SOMI::Role->new('somi:test:alpha:beta.write');
ok($role1);
ok($role0->allows($role1));

my $role2 = SOMI::Role->new('somi:test2:alpha:beta.write');
ok($role2);
ok(!$role0->allows($role2));

ok(!$role0->allows('somi:test3:alpha.read'));
ok($role0->allows('somi:test:alpha.read'));
ok(!SOMI::Role->new('somi:test.read')->allows('somi:test2:alpha:beta.write'));

ok(SOMI::Role->new('openapi')->stringify eq 'openapi');

done_testing();
