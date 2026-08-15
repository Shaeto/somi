#!/usr/bin/perl

use strict;
use warnings;

use lib '../lib/perl';

use SOMI::Utils::File;

use JSON;

my $filename = $ARGV[0];
my $json = JSON->new->allow_nonref;
my $json_data = SOMI::Utils::File::get_text($filename);

print "$filename\n";

eval {
  my $value = $json->decode( $json_data );

  my @cc = qw(confirmation list order required uniqueKeys);

  foreach my $l (@cc) {
    next unless exists($value->{$l});
    foreach my $p (@{$value->{$l}}) {
      if (!exists($value->{properties}->{$p})) {
        die "Absent property \"$p\" in \"$l\" array, $filename";
      }
    }
  }
};

if ($@) {
  my $details = $@;

  if ($details =~ /at character offset (\d+)/) {
      my $error_pos = $1;

      $error_pos -= 32;
      $error_pos = 0 if $error_pos < 0;

      print STDERR substr($json_data, $error_pos, 64) . "\n";
  }
  die $@;
}
