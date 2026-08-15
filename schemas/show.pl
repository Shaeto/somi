#!/usr/bin/perl

# утилита показывающая списки имён всех свойств - по таблицам и объединенный

use strict;
use warnings;

use lib '../lib/perl';

use SOMI::Utils::File;

use File::Basename;
use JSON;

sub readProperties {
    my $filename = shift;

    my $json      = JSON->new->allow_nonref;
    my $json_data = SOMI::Utils::File::get_text($filename);

    my @names;

    eval {
        my $scheme = $json->decode($json_data);

        my $properties = $scheme->{properties};

        if ( defined($properties) ) {
            @names = keys %$properties;
        }
    };

    return \@names;
}

my %all_names;

for ( my $i = 0 ; $i < $#ARGV ; $i++ ) {
    my $path = $ARGV[$i];
    my ( $name, $dir, $ext ) = fileparse( $path, qr/\.[^.]*/ );
    my $names = readProperties($path);
    foreach my $pn ( sort { lc($a) cmp lc($b) } @$names ) {
        print "$name :: $pn\n";
        $all_names{$pn} = 1;
    }
}

print "\n";

foreach my $pn ( sort { lc($a) cmp lc($b) } keys %all_names ) {
    print "$pn\n";
}
