package SOMI::CLI::Module::Study;

use strict;
use warnings;

use Data::Dumper;
use POSIX qw(strftime);
use Text::Table;
use SOMI::Const;
use SOMI::Model::StorageBase;
use SOMI::Model::Storages;
use SOMI::Model::Study;
use SOMI::Utils::Units;
use SOMI::View::RouteStatus;
use SOMI::Utils::DateTime;

my $lex = [
    'dicom' => [
        'router' => [
            'trace' => {
                -handler => \&print_route_info,
                study    => { -type => 'string' },
                storage  => { -type => 'string', -format => 'storage-name' },
                path     => { -type => 'string' }
            },
            'cids' => {
                -handler => \&print_route_cids,
                study    => { -type => 'string' },
                storage  => { -type => 'string', -format => 'storage-name' },
                path     => { -type => 'string' }
            },
            'objects' => {
                -handler => \&print_route_objects,
                study    => { -type => 'string' },
                storage  => { -type => 'string', -format => 'storage-name' },
                path     => { -type => 'string' },
                route    => { -type => 'string' }
            }
        ],
        'study' => [
            'objects' => {
                -handler        => \&print_study_objects,
                study           => { -type => 'string' },
                storage         => { -type => 'string', -format => 'storage-name' },
                path            => { -type => 'string' },
                'map-uid-names' => { -type => 'boolean', default => 'yes' }
            }
        ]
    ]
];

sub getlex {
    return $lex;
}

sub my_datetime {
    my $t = shift;

    return '--/--/--' unless $t;

    return POSIX::strftime( '%F %T', localtime($t) );
}

sub print_route_info {
    my $cli    = shift;
    my $params = shift || {};

    my $study;

    if ( exists( $params->{path} ) ) {

        my $storage = SOMI::Model::StorageBase->new( $params->{path} );
        if ( defined($storage) ) {

            # open study from provided path
            $study = $storage->study;
            if ( !defined($study) ) {
                $cli->error( 'failed to load study from ' . $params->{path} );
                return (0, undef);
            }
        }
        else {
            $cli->error( 'failed to load simple storage from ' . $params->{path} );
            return (0, undef);
        }
    }
    else {
        my $storage_name = $params->{storage} || '';
        my $study_uid    = $params->{study}   || '';

        my $storage = SOMI::Model::Storages::load_storage($storage_name);
        if ( !defined($storage) || !$storage->exists ) {
            $cli->error( "failed to open storage '" . $storage_name . "'" );
            return (0, undef);
        }

        $study = $storage->study($study_uid);
        if ( !defined($study) ) {
            $cli->error("failed to open study '$storage_name:$study_uid'");
            return (0, undef);
        }
    }

    my $output = "Study: " . $study->uid . " [" . $study->patient->name . ' ' . $study->accnum . "]\n";

    my @cols;

    push @cols, ( \'| ', { title => 'started' } );
    push @cols, ( \'| ', { title => 'finished' } );
    push @cols, ( \'| ', { title => 'uid' } );
    push @cols, ( \'| ', { title => 'dest' } );
    push @cols, ( \'| ', { title => 'subject' } );
    push @cols, ( \'| ', { title => 'sent' } );
    push @cols, ( \'| ', { title => 'missed' } );
    push @cols, ( \'| ', { title => 'status' } );
    push @cols, ( \'| ', { title => 'res' } );
    my $tb = Text::Table->new(@cols);

    $output .= "Routes:\n";
    my $routes = $study->routes;

    my @data;
    for ( my $i = 0 ; $i < $routes->num ; $i++ ) {
        my $r = $routes->route($i);

        my $added    = $r->added || $study->created;
        my $finished = $r->finished;

        my $delay = $added + $r->delay;

        my $ruid = $r->uid;

        if ( substr( $ruid, 0, 3 ) eq 'log' ) {
            $ruid = '_' . substr( $ruid, -36 );
        }

        my $num_route_objects = $r->num;
        my $num_sent          = $r->num_routed;

        my @row = (
            my_datetime($added), my_datetime($finished), $ruid, $r->ae . ':' . $r->host . ':' . $r->port,
            $r->subject,         $num_sent,
            $num_route_objects - $num_sent,
            SOMI::View::RouteStatus::format( $r->route_status ),
            $r->reason
        );

        push @data, \@row;
    }

    $tb->load( sort { $a->[0] cmp $b->[0] } @data );
    $output .= $tb;

    if (0) {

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

            $output .= "Destination: " . $r->ae . ":" . $r->host . ":" . $r->port . "\n";
            $output .= "Priority: " . $r->priority . "\n";
            $output .= "Status: " . $r->route_status . "\n";
            $output .= "Abs speed: " . $r->abs_speed . " b/s\n";
            $output .= "Rel speed: " . $r->rel_speed . " b/s\n";
            my ( $start_time, $end_time ) = $r->route_time;
            $output .= "Route time: " . ( $end_time - $start_time ) . " s\n";
            $output .= "Graph: " . Dumper( $r->graph() ) . "\n";

            my $added    = $r->added || $study->created;
            my $finished = $r->finished;

            my $delay = $added + $r->delay;

            $output .= 'Task added at ' . my_datetime($added) . "\n";
            if ( $delay > $added ) {
                if ( $delay < $finished ) {
                    $output .= 'Task was delayed until ' . my_datetime($delay) . "\n";
                }
                else {

                    # important - task is delayed!
                    $output .= 'Task is delayed until ' . my_datetime($delay) . "\n";
                }
            }

            if ( $finished > 0 ) {
                $output .= 'Task finished at ' . my_datetime($finished) . " with status '" . $r->reason . "'\n";
            }
            else {
                $output .= "Task still in progress\n";
            }

            $output .= "\n";

            my $subj = $r->subject;

            if ($subj) {
                $output .= "Routing subject: " . $subj . "\n";

                if ( $subj ne 'study' ) {

                    # we don not need to dump subjects for 'study' subject
                    my $subjs = $r->subjects;

                    if ($subjs) {
                        foreach ( @{$subjs} ) {
                            $output .= "\t" . $_ . "\n";
                        }
                    }
                }
            }
            $output .= "\n";

            # okay now print sorted list of routed images
            $output .= "Routed objects\n";

            my $uids = $r->uids;

            if ( !scalar( @{$uids} ) ) {
                $output .= "NO ROUTED OBJECTS!\n";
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

                    $output .= "\t$obj_uid";

                    if ( $route_time > 0 ) {
                        $output .= ", routed at " . strftime( "%a %b %e %H:%M:%S %Y %Z", $route_time ) . "($route_time)";
                    }
                    elsif ( $route_time == 0 ) {
                        $output .= ", FAILED";
                    }
                    $output .= ", status '" . $r->uid_route_status($obj_uid) . "'";

                    if ($route_commited) {
                        $output .= $r->uid_is_commited ? ", commited" : ", NOT COMMITED";
                    }

                    $output .= ", size " . $obj_size;

                    $output .= "\n";
                }
            }

            $output .= "\n\n";
        }
    }
    return (1, $output);
}

sub print_route_cids {
    my $cli    = shift;
    my $params = shift || {};

    my $study;

    if ( exists( $params->{path} ) ) {

        my $storage = SOMI::Model::StorageBase->new( $params->{path} );
        if ( defined($storage) ) {

            # open study from provided path
            $study = $storage->study;
            if ( !defined($study) ) {
                $cli->error( 'failed to load study from ' . $params->{path} );
                return (0, undef);
            }
        }
        else {
            $cli->error( 'failed to load simple storage from ' . $params->{path} );
            return (0, undef);
        }
    }
    else {
        my $storage_name = $params->{storage} || '';
        my $study_uid    = $params->{study}   || '';

        my $storage = SOMI::Model::Storages::load_storage($storage_name);
        if ( !defined($storage) || !$storage->exists ) {
            $cli->error( "failed to open storage '" . $storage_name . "'" );
            return (0, undef);
        }

        $study = $storage->study($study_uid);
        if ( !defined($study) ) {
            $cli->error("failed to open study '$storage_name:$study_uid'");
            return (0, undef);
        }
    }

    my $output = "Study: " . $study->uid . " [" . $study->patient->name . ' ' . $study->accnum . "]\n";

    $output .= "Routes:\n";
    my $routes = $study->routes;

    for ( my $i = 0 ; $i < $routes->num ; $i++ ) {
        my $r = $routes->route($i);

        if ( defined($r) ) {
            $output .= "\n" . $r->uid . "\n";
            my @cols;

            push @cols, ( \'| ', { title => 'cid' } );
            push @cols, ( \'| ', { title => 'started' } );
            push @cols, ( \'| ', { title => 'finished' } );
            push @cols, ( \'| ', { title => 'src ae' } );
            push @cols, ( \'| ', { title => 'src host' } );
            push @cols, ( \'| ', { title => 'dst ae' } );
            push @cols, ( \'| ', { title => 'dst host' } );
            push @cols, ( \'| ', { title => 'dst port' } );
            push @cols, ( \'| ', { title => 'data size' } );
            push @cols, ( \'| ', { title => 'data time' } );
            my $tb   = Text::Table->new(@cols);
            my $cids = $r->cids;

            foreach ( sort { $a->[0] <=> $b->[0] } @{$cids} ) {
                my ( $cid, $t1, $t2, $src_ae, $src_host, $dst_ae, $dst_host, $dst_port, $data_size, $data_time ) = @{$_};

                if ($t1) {
                    $t1 = SOMI::Utils::DateTime::format_datetime_iso8601_ms($t1);
                }
                else {
                    $t1 = '';
                }

                if ($t2) {
                    $t2 = SOMI::Utils::DateTime::format_datetime_iso8601_ms($t2);
                }
                else {
                    $t2 = '';
                }

                $data_size = SOMI::Utils::Units::formatSize($data_size);
                $data_time = SOMI::Utils::Units::formatTimeMS($data_time);

                $tb->add( $cid, $t1, $t2, $src_ae, $src_host, $dst_ae, $dst_host, $dst_port, $data_size, $data_time );
            }
            $output .= $tb;
        }
    }
    return (1, $output);
}

sub print_route_objects {
    my $cli    = shift;
    my $params = shift || {};

    my $study;

    if ( exists( $params->{path} ) ) {

        my $storage = SOMI::Model::StorageBase->new( $params->{path} );
        if ( defined($storage) ) {

            # open study from provided path
            $study = $storage->study;
            if ( !defined($study) ) {
                $cli->error( 'failed to load study from ' . $params->{path} );
                return (0, undef);
            }
        }
        else {
            $cli->error( 'failed to load simple storage from ' . $params->{path} );
            return (0, undef);
        }
    }
    else {
        my $storage_name = $params->{storage} || '';
        my $study_uid    = $params->{study}   || '';

        my $storage = SOMI::Model::Storages::load_storage($storage_name);
        if ( !defined($storage) || !$storage->exists ) {
            $cli->error( "failed to open storage '" . $storage_name . "'" );
            return (0, undef);
        }

        $study = $storage->study($study_uid);
        if ( !defined($study) ) {
            $cli->error("failed to open study '$storage_name:$study_uid'");
            return (0, undef);
        }
    }

    my $route_uid = $params->{route} || '';
    if ( !length($route_uid) ) {
        $cli->error('provide \'route\' uid parameter');
        return (0, undef);
    }

    my $output = "Study: " . $study->uid . " [" . $study->patient->name . ' ' . $study->accnum . "]\n";

    my $routes = $study->routes;

    for ( my $i = 0 ; $i < $routes->num ; $i++ ) {
        my $r = $routes->route($i);
        if ( $r->uid eq $route_uid ) {
            $output .= "Route "
              . $r->uid . ' ('
              . $r->ae . ':'
              . $r->host . ':'
              . $r->port
              . ') started '
              . SOMI::Utils::DateTime::format_datetime_iso8601( $r->started ) . "\n";

            my @cols;

            push @cols, ( \'| ', { title => 'uid' } );
            push @cols, ( \'| ', { title => 'cid' } );
            push @cols, ( \'| ', { title => 'started' } );
            push @cols, ( \'| ', { title => 'finished' } );
            push @cols, ( \'| ', { title => 'size' } );
            push @cols, ( \'| ', { title => 'status' } );

            my $tb   = Text::Table->new(@cols);
            my $uids = $r->uids;

            my @uids_route_status;

            foreach ( @{$uids} ) {
                push @uids_route_status, [ $_, $r->uid_route_status($_) ];
            }
            foreach ( sort { $a->[2] <=> $b->[2] } @uids_route_status ) {
                my ( $uid, $cid, $t1, $t2, $s1, $status ) = @{$_};

                if ($t1) {
                    $t1 = SOMI::Utils::DateTime::format_datetime_iso8601_ms($t1);
                }
                else {
                    $t1 = '';
                }

                if ($t2) {
                    $t2 = SOMI::Utils::DateTime::format_datetime_iso8601_ms($t2);
                }
                else {
                    $t2 = '';
                }

                $s1 = SOMI::Utils::Units::formatSize($s1);

                $tb->add( $uid, $cid, $t1, $t2, $s1, $status );
            }
            $output .= $tb;
            last;
        }
    }

    return (1, $output);
}

sub print_study_objects {
    my $cli    = shift;
    my $params = shift || {};

    my $map_uid_names = $params->{'map-uid-names'} || 1;
    my $study;

    if ( exists( $params->{path} ) ) {

        my $storage = SOMI::Model::StorageBase->new( $params->{path} );
        if ( defined($storage) ) {

            # open study from provided path
            $study = $storage->study;
            if ( !defined($study) ) {
                $cli->error( 'failed to load study from ' . $params->{path} );
                return (0, undef);
            }
        }
        else {
            $cli->error( 'failed to load simple storage from ' . $params->{path} );
            return (0, undef);
        }
    }
    else {
        my $storage_name = $params->{storage} || '';
        my $study_uid    = $params->{study}   || '';

        my $storage = SOMI::Model::Storages::load_storage($storage_name);
        if ( !defined($storage) || !$storage->exists ) {
            $cli->error("failed to open storage '$storage_name'");
            return (0, undef);
        }

        $study = $storage->study($study_uid);
        if ( !defined($study) ) {
            $cli->error("failed to open study '$storage_name:$study_uid'");
            return (0, undef);
        }
    }

    my $output = 'Study: ' . $study->uid . ' [' . $study->patient->name . ' ' . $study->accnum . "]\n";

    my @cols;

    push @cols, ( \'| ', { title => 'cid' } );
    push @cols, ( \'| ', { title => 'started' } );
    push @cols, ( \'| ', { title => 'finished' } );
    push @cols, ( \'| ', { title => 'added' } );
    push @cols, ( \'| ', { title => 'uid' } );
    push @cols, ( \'| ', { title => 'sop' } );
    push @cols, ( \'| ', { title => 'xfr' } );
    push @cols, ( \'| ', { title => 'size' } );
    push @cols, ( \'| ', { title => 'is_dup' } );
    my $tb = Text::Table->new(@cols);

    $output .= "Objects:\n";
    my $num_objects = $study->num_objects;

    my @data;
    for ( my $i = 0 ; $i < $num_objects ; $i++ ) {
        my $obj = $study->object_by_idx($i);
        if ( defined($obj) ) {
            my @row;
            my ( $cid, $t1, $t2, $t3, $size ) = (
                $obj->receive_cid,          $obj->receive_time_start, $obj->receive_time_end,
                $obj->receive_time_created, $obj->receive_size
            );

            my $uid = $obj->uid;
            my $sop = $obj->sop($map_uid_names);
            my $xfr = $obj->xfr($map_uid_names);

            push @data, [ $cid, $t1, $t2, $t3, $uid, $sop, $xfr, $size, 'no' ];

            my $num_dups = $obj->num_dups;
            for ( my $j = 0 ; $j < $num_dups ; $j++ ) {
                my $dup = $obj->dup($j);
                if ( defined($dup) ) {
                    ( $cid, $t1, $t2, $t3, $size ) = (
                        $dup->receive_cid,          $dup->receive_time_start, $dup->receive_time_end,
                        $dup->receive_time_created, $dup->receive_size
                    );

                    $sop = $dup->sop($map_uid_names);
                    $xfr = $dup->xfr($map_uid_names);

                    push @data, [ $cid, $t1, $t2, $t3, $uid, $sop, $xfr, $size, 'yes' ];
                }
            }
        }
    }

    my @sdata = sort { $a->[1] == $b->[1] ? $a->[0] <=> $b->[0] : $a->[1] <=> $b->[1] } @data;

    foreach (@sdata) {
        my ( $cid, $t1, $t2, $t3, $uid, $sop, $xfr, $size, $is_dup ) = @{$_};

        if ($t1) {
            $t1 = SOMI::Utils::DateTime::format_datetime_iso8601_ms($t1);
        }
        else {
            $t1 = '';
        }

        if ($t2) {
            $t2 = SOMI::Utils::DateTime::format_datetime_iso8601_ms($t2);
        }
        else {
            $t2 = '';
        }

        if ($t3) {
            $t3 = SOMI::Utils::DateTime::format_datetime_iso8601_ms($t3);
        }
        else {
            $t3 = '';
        }
        $size = SOMI::Utils::Units::formatSize($size);

        $tb->add( $cid, $t1, $t2, $t2, $uid, $sop, $xfr, $size, $is_dup );
    }
    $output .= $tb;

    return (1, $output);
}

1;

__END__

=head1 NAME
SOMI::CLI::Module::Study

=head1 AUTHOR
Evgeny Sabelskiy E<lt>evgeny.sabelskiy@yandex.ruE<gt>

=head1 COPYRIGHT AND LICENSE

Copyright 2026 Evgeny Sabelskiy.

SPDX-License-Identifier: AGPL-3.0-or-later

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU Affero General Public License as
published by the Free Software Foundation, either version 3 of the
License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
GNU Affero General Public License for more details.

You should have received a copy of the GNU Affero General Public License
along with this program. If not, see L<https://gnu.org>.

=cut
