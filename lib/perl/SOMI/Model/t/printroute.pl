#!/usr/bin/perl

use strict;
use warnings;

use Carp;

use lib '../../..';

use Data::Dumper;
use POSIX;
use SOMI::Model::Storages;
use DateTime;
use DateTime::TimeZone;

our $LocalTZ = DateTime::TimeZone->new( name => 'local' );

sub my_datetime {
    my $t = shift;

    return '--/--/--' unless $t;

    my $dt = DateTime->from_epoch( epoch => $t, time_zone => $LocalTZ );

    return $dt->strftime('%x %X %Z');
}

print "\n";

#my $storage_name = 'test';
my $storage_name = 'default';

my $x = SOMI::Model::Storages::load_storage($storage_name);

croak "Failed to open storage $storage_name!" unless $x;

my $studies = $x->studies;

croak "Failed to get list of studies!" unless $studies;

croak "No studies in the storage!" unless scalar( @{$studies} );

my $study_uid = $studies->[0];

#my $study_uid = '1.2.643.2.133.3.3706242443.6828.1369601135.965';
#my $study_uid = '1.3.12.2.1107.5.2.6.23030.30000013033005511125000000025'; # my little pony
#my $study_uid = '1.2.643.2.133.3.416350207.2384.1369581536.559';
#my $study_uid = '1.2.643.2.133.3.2186018202.4412.1369640209.882';

#my $study_uid = '1.2.643.2.133.3.416350207.4164.1370276175.704';
#my $study_uid = '1.2.643.2.133.3.1652747773.5788.1370597646.477';
#my $study_uid = '5.4.45.6.3.2.34.56.7';
#my $study_uid = '0';
#my $study_uid = '1.2.643.2.133.3.2186018202.7044.1371221144.817';

my $study = $x->study($study_uid);

print "Routes for " . $x->name . ":$study_uid\n\n";

my $routes = $study->routes;

# make list of routes and sort by add time
my %routes_by_time = ();
for ( my $i = 0 ; $i < $routes->num ; $i++ ) {
    my $r = $routes->route($i);

    my $added = $r->added || $study->created;

    $routes_by_time{ $r->uid } = $added;
}

# okay now iterate through routes sorted by add time
foreach my $route_idx (
    sort { $routes_by_time{$a} <=> $routes_by_time{$b} || $a cmp $b }
    keys %routes_by_time
  )
{
    my $r = $routes->route($route_idx);

    print "Destination: " . $r->ae . ":" . $r->host . ":" . $r->port . "\n";
    print "Priority: " . $r->priority . "\n";
    print "Status: " . $r->route_status . "\n";
    print "Abs speed: " . $r->abs_speed . " b/s\n";
    print "Rel speed: " . $r->rel_speed . " b/s\n";
    my ( $start_time, $end_time ) = $r->route_time;
    print "Route time: " . ( $end_time - $start_time ) . " s\n";
    print "Graph: " . Dumper( $r->graph() ) . "\n";

    my $added    = $r->added || $study->created;
    my $finished = $r->finished;

    my $delay = $added + $r->delay;

    print "Task added at " . my_datetime($added) . "\n";
    if ( $delay > $added ) {
        if ( $delay < $finished ) {
            print "Task was delayed until " . my_datetime($delay) . "\n";
        }
        else {

            # important - task is delayed!
            print "Task is delayed until " . my_datetime($delay) . "\n";
        }
    }

    if ( $finished > 0 ) {
        print "Task finished at " . my_datetime($finished) . " with status '" . $r->reason . "'\n";
    }
    else {
        print "Task still in progress\n";
    }

    print "\n";

    my $subj = $r->subject;

    if ($subj) {
        print "Routing subject: " . $subj . "\n";

        if ( $subj ne 'study' ) {

            # we don not need to dump subjects for 'study' subject
            my $subjs = $r->subjects;

            if ($subjs) {
                foreach ( @{$subjs} ) {
                    print "\t" . $_ . "\n";
                }
            }
        }
    }
    print "\n";

    # okay now print sorted list of routed images
    print "Routed objects\n";

    my $uids = $r->uids;

    if ( !scalar( @{$uids} ) ) {
        print "NO ROUTED OBJECTS!\n";
    }
    else {

        my %objects_by_time = ();
        foreach ( @{$uids} ) {
            $objects_by_time{$_} = $r->uid_is_routed($_);
        }

        my $route_commited = $r->commited;

        foreach my $obj_uid (
            sort { $objects_by_time{$a} <=> $objects_by_time{$b} || $a cmp $b }
            keys %objects_by_time
          )
        {
            my $route_time = $objects_by_time{$obj_uid};
            my $obj        = $study->object($obj_uid);

            my $obj_size = $obj ? $obj->size : 'unknown';

            print "\t$obj_uid";

            if ( $route_time > 0 ) {
                print ", routed at " . my_datetime($route_time) . "($route_time)";
            }
            elsif ( $route_time == 0 ) {
                print ", FAILED";
            }
            print ", status '" . $r->uid_route_status($obj_uid) . "'";

            if ($route_commited) {
                print $r->uid_is_commited ? ", commited" : ", NOT COMMITED";
            }

            print ", size " . $obj_size;

            print "\n";
        }
    }

    print "\n\n";
}
