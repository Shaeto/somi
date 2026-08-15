#!/usr/bin/perl

use strict;
use warnings;

use Carp;

use lib '../../..';

use SOMI::Model::Storages;

my $storage_name = 'default';

my $x = SOMI::Model::Storages::load_storage($storage_name);

croak "Failed to open storage $storage_name!" unless $x;

my $studies = $x->studies;

croak "Failed to get list of studies!" unless $studies;

my $unrouted = {};

for my $suid ( @{$studies} ) {
    my $study = $x->study($suid);

    next unless $study;
    my $routes = $study->routes;
    next unless $routes;

    for ( my $i = 0 ; $i < $routes->num ; $i++ ) {
        my $r = $routes->route($i);

        next unless $r;

        my $rhash      = $r->ae . ':' . $r->host . ':' . $r->port;
        my $image_uids = $r->uids;

        if ($image_uids) {
            foreach ( @{$image_uids} ) {
                if ( $r->uid_is_routed($_) ) {
                    $unrouted->{$rhash} = {} unless exists $unrouted->{$rhash};

                    my $rh = $unrouted->{$rhash};
                    $rh->{$suid} = {} unless exists $rh->{$suid};

                    my $rhs = $rh->{$suid};
                    $rhs->{$_} = 0;
                }
            }
        }
    }
}

use Data::Dumper;

print Dumper($unrouted);
