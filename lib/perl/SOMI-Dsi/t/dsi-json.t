use Test::More tests => 27;
use JSON;

use strict;
use warnings;

BEGIN { use_ok('SOMI::Dsi::Dataset') }

#########################

my $x = new SOMI::Dsi::Dataset();
ok($x);

ok( !$x->is_ok );

ok( $x->open('t/test.dsi') );

ok( $x->is_ok );

my $str = $x->toJSON( 1, 1 );
ok( defined($str) && length($str), "dsi => json" );

my $json = JSON->new->allow_nonref;

ok( $json, "initialize json" );

my $j = $json->decode($str);

ok( defined($j) && ref($j) eq 'HASH', 'parse json' );

ok( exists( $j->{"00280011"} ) && $j->{"00280011"}->{"Value"}->[0] == 256, "validate json" );
ok(
    exists( $j->{"sq1"} )
      && exists( $j->{"sq1"}->{"sq2"} )
      && exists( $j->{"sq1"}->{"sq2"}->{"int"} )
      && $j->{"sq1"}->{"sq2"}->{"int"} == 123,
    "validate json"
);

ok(      exists( $j->{"00400275"} )
      && exists( $j->{"00400275"}->{"Value"}->[0]->{"00400009"} )
      && $j->{"00400275"}->{"Value"}->[0]->{"00400009"}->{"Value"}->[0] eq "29992361" );

ok( $j->{"00400275"}->{"Value"}->[0]->{"00400009"}->{"vr"} eq 'SH' );
ok( $j->{"00400275"}->{"vr"} eq 'SQ' );

$str = $x->toJSON( 1, 0 );
ok( defined($str) && length($str), "dsi tags => json" );
ok( $json, "initialize json" );

$j = $json->decode($str);
ok( defined($j) && ref($j) eq 'HASH', 'parse json' );

ok( exists( $j->{"00280011"} ) && $j->{"00280011"}->{"Value"}->[0] == 256, "validate json" );
ok( !exists( $j->{"sq1"} ), "validate json" );

ok( $j->{ "00080070" }->{ "Value" }->[0] eq 'OOO N"ovoSc\'ript`', "check escaped field");

my $ref = SOMI::Dsi::Dataset->new();
ok($ref, "create ref object");
ok($ref->create, "init ref object");
ok($ref->is_ok);
ok($ref->set(0x0008, 0x0070, ''), "add ref field");

$str = $x->toJSON( 1, 0, undef, $ref );
ok($str, "convert to JSON using ref object");
$j = $json->decode($str);
ok( defined($j) && ref($j) eq 'HASH', 'parse json' );
ok(scalar(keys(%{$j})) == 1, "check num of fields");
ok( $j->{ "00080070" }->{ "Value" }->[0] eq 'OOO N"ovoSc\'ript`', "check escaped field");
