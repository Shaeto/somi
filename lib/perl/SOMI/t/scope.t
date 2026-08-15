use strict;
use warnings;

use Test::More;

my $tests => 0;

BEGIN { use_ok('SOMI::Scope'); }

sub compare {
  my $a1 = shift;
  my $a2 = shift;

  return 0 unless scalar(@$a1) == scalar(@$a2);

  for(my $i = 0; $i < scalar(@$a1); $i++) {
    return 0 if $a1->[$i] ne $a2->[$i];
  }

  return 1;
}

my $scope0 = SOMI::Scope->new('somi');
ok($scope0);
ok(compare($scope0->path, [ 'somi' ]));
ok($scope0->stringify eq 'somi');

my $scope1 = SOMI::Scope->new('somi:test');
ok($scope1);
ok(compare($scope1->path, [ 'somi', 'test' ]));

my $scope2 = SOMI::Scope->new('somi:test2');
ok($scope2);
ok(compare($scope2->path, [ 'somi', 'test2' ]));

my $scope3 = SOMI::Scope->new('somi:test:alpha');
ok($scope3);
ok(compare($scope3->path, [ 'somi', 'test', 'alpha' ]));

my $scope4 = SOMI::Scope->new('somi:test2');
ok($scope4);
ok(compare($scope4->path, [ 'somi', 'test2' ]));

my $scope5 = SOMI::Scope->new('somi:test2:beta');
ok($scope5);
ok(compare($scope5->path, [ 'somi', 'test2', 'beta' ]));
ok($scope5->stringify eq 'somi:test2:beta');

ok(!$scope0->has($scope1));
ok(!$scope0->has('somi:test'));
ok($scope5->has($scope4));
ok($scope5->has('somi:test2'));

ok($scope0->contains($scope1));
ok($scope0->contains('somi:test'));
ok(!$scope1->contains($scope0));
ok(!$scope1->contains('somi'));

ok($scope4->contains($scope5));
ok($scope4->contains('somi:test2:beta'));
ok(!$scope5->contains($scope4));
ok($scope0->contains($scope5));

done_testing();
