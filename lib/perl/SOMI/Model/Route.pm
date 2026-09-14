package SOMI::Model::Route;

use strict;
use warnings;

use POSIX;
use SOMI::Dsi::Dataset;
use SOMI::Utils::Parser;
use SOMI::Model::Graph;
use List::Util qw[min max];

use constant SKIP_TAGS => {
    ae            => 1,
    host          => 1,
    port          => 1,
    delay         => 1,
    reason        => 1,
    subject       => 1,
    finished      => 1,
    priority      => 1,
    subjects      => 1,
    added         => 1,
    started       => 1,
    cid           => 1,
    my_ae         => 1,
    my_host       => 1,
    commitreq     => 1,
    commit_status => 1
};

#### Class Methods ####

sub new {

    # constructor
    my $class = shift;

    # reference to SOMI::Model::Study
    my $study = shift;
    my $route = shift;

    return undef
      unless $route && !$route->isLeaf();

    my $self = { study => $study, route => $route, cached_obj_props => {} };

    bless $self, $class;
    return $self;
}

# get route destination AE Title
sub ae {
    my $self = shift;

    return $self->{route}->getStrValueDef( '', 'ae' );
}

# get route destination host name
sub host {
    my $self = shift;

    return $self->{route}->getStrValueDef( '', 'host' );
}

# get route destination port number
sub port {
    my $self = shift;

    return $self->{route}->getStrValueDef( '', 'port' );
}

# delay for routing task, seconds. 0 if not delayed
sub delay {
    my $self = shift;

    return $self->{route}->getStrValueDef( 0, 'delay' );
}

# last known routing status info
sub reason {
    my $self = shift;

    return $self->{cached_reason} if exists( $self->{cached_reason} );

    my $reason = $self->{route}->getStrValueDef( '', 'reason' );
    $self->{cached_reason} = $reason;

    return $reason;
}

# routing subject (study, series, object)
sub subject {
    my $self = shift;

    return $self->{route}->getStrValueDef( 'study', 'subject' );
}

# connection id
sub cid {
    my $self = shift;

    return $self->{route}->getStrValueDef( '', 'cid' );
}

# calling ae title
sub my_ae {
    my $self = shift;

    return $self->{route}->getStrValueDef( '', 'my_ae' );
}

# calling host name
sub my_host {
    my $self = shift;

    return $self->{route}->getStrValueDef( '', 'my_host' );
}

sub subjects {
    my $self = shift;

    my @subjs = ();

    my $s = $self->{route}->getStr('subjects');

    return undef unless $s && !$s->isLeaf;

    for ( my $i = 0 ; $i < $s->cardStr ; $i++ ) {
        my $ss = $s->getStr($i);

        push @subjs, $ss->getName if $ss;
    }

    return \@subjs;
}

sub added {
    my $self = shift;

    return $self->{route}->getStrValueDef( 0, 'added' );
}

sub commit_required {
    my $self = shift;

    return $self->{route}->getStrValueDef( 0, 'commitreq' );
}

# temp solution, need to get real start time
sub started {
    my $self = shift;

    my ( $started, $finished ) = $self->route_time;

    return $started;
}

sub finished {
    my $self = shift;

    my ( $started, $finished ) = $self->route_time;

    return $finished;
}

# get route priority
sub priority {
    my $self = shift;

    return $self->{route}->getStrValueDef( 0, 'priority' );
}

# get route path UID
sub uid {
    my $self = shift;

    return $self->{route}->getName;
}

# return array of route(d) objects UIDs
sub uids {
    my $self = shift;

    return $self->{uids} if exists $self->{uids};

    my @uids = ();

    # load list of matched objects
    my $study    = $self->{study};
    my $subject  = $self->subject;
    my $subjects = $self->subjects;

    my %hsubj = ();

    # convert subjects to hash to improve search speed
    foreach ( @{$subjects} ) {
        $hsubj{$_} = 1;
    }

    if ($study) {
        for ( my $si = 0 ; $si < $study->num ; $si++ ) {
            my $series = $study->series($si);
            if ($series) {
                for ( my $oi = 0 ; $oi < $series->num ; $oi++ ) {
                    my $obj_uid = $series->object_uid($oi);
                    if ( defined($obj_uid) ) {
                        my $subjvalue;

                        if ( $subject eq 'study' ) {
                            $subjvalue = $study->uid;
                        }
                        elsif ( $subject eq 'series' ) {
                            $subjvalue = $series->uid;
                        }
                        elsif ( $subject eq 'image' ) {
                            $subjvalue = $obj_uid;
                        }

                        push( @uids, $obj_uid )
                          if defined $subjvalue && length $subjvalue && exists $hsubj{$subjvalue};
                    }
                }
            }
        }
    }

    $self->{uids} = \@uids;

    return \@uids;
}

# return number of route(d) objects UIDs
sub num {
    my $self = shift;

    return scalar( @{ $self->uids } );
}

# return ref to array of NOT matched for routing objects UIDs
sub not_matched_uids {
    my $self = shift;

    return $self->{nm_uids} if exists $self->{nm_uids};

    my $matched_uids = $self->uids;

    my @nm_uids = ();

    my $study = $self->{study};

    if ($study) {
        my $matched = {};

        foreach my $muid (@$matched_uids) {
            $matched->{$muid} = 1;
        }

        my $objects = $study->objects;
        if ($objects) {
            foreach my $pair (@$objects) {
                push @nm_uids, $pair->[0] unless exists( $matched->{ $pair->[0] } );
            }
        }
    }

    $self->{nm_uids} = \@nm_uids;

    return \@nm_uids;
}

sub num_routed {
    my $self = shift;

    my $n = $self->num;
    my $r = 0;

    for ( my $i = 0 ; $i < $n ; $i++ ) {
        $r++ if $self->object_is_routed($i);
    }

    return $r;
}

# return path route status
sub route_status {
    my $self = shift;

    return $self->{cached_route_status} if exists $self->{cached_route_status};

    my $status      = 0;
    my $num_sent    = 0;
    my $num_failed  = 0;
    my $num_notsent = 0;
    my $uids        = $self->uids;

    my $n = $self->num;
    for ( my $i = 0 ; $i < $n ; $i++ ) {
        my $obj_status = $self->uid_route_status( $uids->[$i] );

        if ( !defined($obj_status) ) {
            $num_notsent++;
        }
        elsif ( $obj_status ne 'ok' && $obj_status ne 'skip' ) {
            $num_failed++;
        }
        else {
            $num_sent++;
        }
    }

    if ( $num_sent > 0 ) {
        if ( $num_failed == 0 && $num_notsent == 0 ) {
            $status = 2;
        }
        else {
            $status = 3;
        }
    }
    else {
        if ( $num_failed > 0 ) {
            $status = 4;
        }
        else {
            if ( $num_notsent > 0 ) {
                my $reason = $self->reason;
                if ( $reason && $reason ne 'ok' ) {
                    $status = 4;
                }
                else {
                    $status = 1;
                }
            }
            else {
                $status = 2;
            }
        }
    }

    $self->{cached_route_status} = $status;

    return $status;
}

# return object UID by index
sub object_uid {
    my $self = shift;
    my $idx  = shift;

    my $uids = $self->uids;

    return undef if $idx < 0 || $idx >= scalar( @{$uids} );

    return $uids->[$idx];
}

sub _get_object_route_props {
    my $self = shift;
    my $uid  = shift;

    return undef unless defined($uid) && length($uid);

    return $self->{cached_obj_props}->{$uid} if exists( $self->{cached_obj_props}->{$uid} );

    my $obj_props = $self->{route}->getStr($uid);

    return undef unless defined($obj_props);

    my $obj_route_props = alist_to_hash( $obj_props->getValue );
    $self->{cached_obj_props}->{$uid} = $obj_route_props;

    return $obj_route_props;
}

# return object route (unix) time by UID, 0 if was not routed or undef if UID is not valid
sub uid_is_routed {
    my $self = shift;
    my $uid  = shift;

    return undef unless defined($uid) && length($uid);

    my $obj_route_props = $self->_get_object_route_props($uid);

    return -1 unless defined($obj_route_props);

    my $t2 = $obj_route_props->{'t2'} || 0;

    return int( $t2 / 1000 );
}

# t1 - route start time in ms
# t2 - route finish time in ms
# s1 - object transfer size in bytes
# s - route status
# c - is commited flag
# cs - commit status

# return object route status (ok or error message) by UID or undef if UID is not valid
# (cid, route begin time, route end time, route size, status)
sub uid_route_status {
    my $self = shift;
    my $uid  = shift;

    return undef unless defined($uid) && length($uid);

    my $obj_route_props = $self->_get_object_route_props($uid);

    return ( 0, 0, 0, 0, 'didnt try' ) unless defined($obj_route_props);

    my $status;
    my ( $cid, $t1, $t2, $s1 ) = ( 0, 0, 0, 0 );

    if ( exists $obj_route_props->{'t2'} ) {
        $t1  = $obj_route_props->{'t1'} || 0;
        $t2  = $obj_route_props->{'t2'} || 0;
        $s1  = ( $obj_route_props->{'s1'} || 0 ) + 0;
        $cid = ( $obj_route_props->{'c'}  || 0 ) + 0;
    }
    elsif ( exists $obj_route_props->{''} ) {

        # old style route status (only time)
        $t1 = ( $obj_route_props->{''} || 0 ) * 1000;
    }
    else {
        return ( 0, 0, 0, 0, 'didnt try' );
    }

    if ( exists $obj_route_props->{'s'} ) {
        $status = $obj_route_props->{'s'};
    }

    if ( !$status ) {
        if ( $self->reason eq 'ok' ) {
            if ( $t2 > 0 ) {
                return ( $cid, $t1, $t2, $s1, 'ok' );
            }
            else {
                return ( $cid, $t1, $t2, $s1, 'expired' );
            }
        }

        if ( $t2 > 0 ) {
            return ( $cid, $t1, $t2, $s1, 'ok' );
        }
        else {
            return ( $cid, $t1, $t2, $s1, 'rejected' );
        }
        return ( $cid, $t1, $t2, $s1, 'unknown' );
    }

    return ( $cid, $t1, $t2, $s1, $status );
}

# return object route (unix) time by index, 0 if was not routed
sub object_is_routed {
    my $self = shift;
    my $idx  = shift;

    my $uid = $self->object_uid($idx);

    return $self->uid_is_routed($uid);
}

# return object route status (ok or error message) by index
sub object_route_status {
    my $self = shift;
    my $idx  = shift;

    my $uid = $self->object_uid($idx);

    return $self->uid_route_status($uid);
}

# return unix time if object is commited or 0 if not
# by object uid
sub uid_is_commited {
    my $self = shift;
    my $uid  = shift;

    return undef unless defined $uid && length $uid;

    my ( $commit_time, $commit_status ) = $self->uid_commit_status($uid);

    return 0 unless defined($commit_status) && $commit_status eq '0';

    return $commit_time;
}

# return unix time if object is commited or 0 if not
# by object index
sub object_is_commited {
    my $self = shift;
    my $idx  = shift;

    my $uid = $self->object_uid($idx);

    my ( $commit_time, $commit_status ) = $self->uid_commit_status($uid);

    return 0 unless defined($commit_status) && $commit_status eq '0';

    return $commit_time;
}

# return object commit status - pair (unix time of the request, text status) or (undef, undef) if object was not commited
sub uid_commit_status {
    my $self = shift;
    my $uid  = shift;

    return undef unless defined($uid) && length($uid);

    my $obj_route_props = $self->_get_object_route_props($uid);

    return ( undef, undef ) unless defined($obj_route_props);

    return ( undef, undef ) unless exists $obj_route_props->{'ct'};

    my $status;
    my $time;

    $time = $obj_route_props->{'ct'};

    if ( exists $obj_route_props->{'cs'} ) {
        $status = $obj_route_props->{'cs'};
    }
    else {
        $status = 'unknown';
    }

    return ( $time, $status );
}

# return object commit status (ok or error message) by index
sub object_commit_status {
    my $self = shift;
    my $idx  = shift;

    my $uid = $self->object_uid($idx);

    return $self->uid_commit_status($uid);
}

# return path commit status
sub commit_status {
    my $self = shift;

    return $self->{route}->getStrValueDef( 0, 'commit_status' );
}

# return time of the first commit request or 0
sub commited {
    my $self = shift;

    my $commits = $self->{route}->getStr('commits');
    return 0 unless $commits && !$commits->isLeaf && $commits->cardStr;

    my $transaction_params = alist_to_hash( $commits->getStr(0)->getValue );

    return ( $transaction_params->{t1} + 0 );
}

# calculate relative and absolute transfer speeds
sub calc_cache_speed {
    my $self = shift;

    my $uids = $self->uids;

    # first make a sorted list of routing results
    my @routing_results = ();
    my @income_results  = ();
    my $n               = $self->num;
    for ( my $i = 0 ; $i < $n ; $i++ ) {
        my $params = $self->_get_object_route_props( $uids->[$i] );

        next unless defined($params);

        my $obj = $self->{study}->object( $uids->[$i] );

        if ( exists( $params->{'t2'} ) ) {
            my @a = ( $params->{'t1'} || 0, $params->{'t2'} || 0, $params->{'s1'} || 0 );
            push @routing_results, [@a];
        }
        else {

            # old style routing results
            if ( $obj && exists( $params->{''} ) ) {
                push @routing_results, [ ( 0, $params->{''} * 1000, $obj->dicom_size ) ];
            }
        }

        if ($obj) {
            my $a = $obj->first_arrival;
            if ($a) {

                # detailed info is available use it
                #                push @income_results, [ @{$a} ];
                push @income_results, $a;
            }
            else {

                # old style database
                push @income_results, [ ( 0, $obj->created * 1000, $obj->dicom_size ) ];
            }
        }
    }

    my @sorted_routing_results = sort { $a->[1] cmp $b->[1] } @routing_results;

    # okay now check resulting array, fix object routing start time if necessary
    for ( my $i = 0 ; $i < scalar @sorted_routing_results ; $i++ ) {
        if ( $sorted_routing_results[$i]->[0] == 0 ) {
            if ( $i == 0 ) {
                $sorted_routing_results[$i]->[0] = $self->added * 1000;
            }
            else {
                $sorted_routing_results[$i]->[0] =
                  $sorted_routing_results[ $i - 1 ]->[1];

            }
        }

        if ( $sorted_routing_results[$i]->[0] >= $sorted_routing_results[$i]->[1] ) {
            $sorted_routing_results[$i]->[1] =
              $sorted_routing_results[$i]->[0] + 500;
        }
    }

    $self->{cached_routing_results} = \@sorted_routing_results;

    my @sorted_income_results = sort { $a->[1] cmp $b->[1] } @income_results;
    for ( my $i = 0 ; $i < scalar @sorted_income_results ; $i++ ) {
        if ( $sorted_income_results[$i]->[0] == 0 ) {
            if ( $i == 0 ) {
                $sorted_income_results[$i]->[0] =
                  $self->{study}->created * 1000;
            }
            else {
                $sorted_income_results[$i]->[0] =
                  $sorted_income_results[ $i - 1 ]->[1];
            }
        }

        if ( $sorted_income_results[$i]->[0] >= $sorted_income_results[$i]->[1] ) {
            $sorted_income_results[$i]->[1] =
              $sorted_income_results[$i]->[0] + 500;
        }
    }

    $self->{cached_income_results} = \@sorted_income_results;

    # total objects sending time in ms
    my $total_time = 0;

    # total objects size in bytes
    my $total_size = 0;

    for my $r (@sorted_routing_results) {
        $total_time += ( $r->[1] - $r->[0] );
        $total_size += $r->[2];
    }

    # result speed bytes/sec
    my $abs_speed = 0;
    if ( $total_time != 0 ) {
        $abs_speed = int( $total_size * 1000 / $total_time );
    }
    $self->{cached_abs_speed} = $abs_speed;

    my $rel_speed = 0;
    $n = scalar @sorted_routing_results;

    $total_time = 0;
    if ( $n >= 1 ) {
        $total_time = $sorted_routing_results[ $n - 1 ]->[1] - $sorted_routing_results[0]->[0];
    }

    if ( $total_time != 0 ) {
        $rel_speed = int( $total_size * 1000 / $total_time );
    }
    $self->{cached_rel_speed} = $rel_speed;

    return $self;
}

# bytes/sec absolutely (dicom network) routing speed
sub abs_speed {
    my $self = shift;

    return $self->{cached_abs_speed} if exists $self->{cached_abs_speed};

    return $self->calc_cache_speed->{cached_abs_speed};
}

# bytes/sec relative (dicom network + image waiting and delays) routing speed
sub rel_speed {
    my $self = shift;

    return $self->{cached_rel_speed} if exists $self->{cached_rel_speed};

    return $self->calc_cache_speed->{cached_rel_speed};
}

# returns pair (start route time, end route time) in seconds or milliseconds (if return_ms is defined)
sub route_time {
    my $self      = shift;
    my $return_ms = shift;

    $self->calc_cache_speed unless exists $self->{cached_routing_results};

    my $route_stat = $self->{cached_routing_results};

    my $n = scalar @{$route_stat};

    my $start_time = 0;
    my $end_time   = 0;

    if ( $n >= 1 ) {
        $start_time = $return_ms ? $route_stat->[0]->[0]        : int( $route_stat->[0]->[0] / 1000 );
        $end_time   = $return_ms ? $route_stat->[ $n - 1 ]->[1] : int( $route_stat->[ $n - 1 ]->[1] / 1000 );
    }

    return ( $start_time, $end_time );
}

sub graph {
    my $self      = shift;
    my $wnd_start = shift;
    my $wnd_len   = shift;

    $self->calc_cache_speed
      unless exists $self->{cached_routing_results};

    my $route_stat      = $self->{cached_routing_results};
    my $num_route_stat  = scalar @{$route_stat};
    my $income_stat     = $self->{cached_income_results};
    my $num_income_stat = scalar @{$income_stat};

    my $igraph;
    my $rgraph;

    $wnd_start = $self->added unless $wnd_start;

    $igraph = SOMI::Model::Graph::make_graph_line( $income_stat, $wnd_start, $wnd_len );
    $rgraph = SOMI::Model::Graph::make_graph_line( $route_stat,  $wnd_start, $wnd_len );

    my @res = ();

    push @res, $igraph;
    push @res, $rgraph;

    my $cids = $self->cids || [];

    my @associations;
    foreach my $cid ( @{$cids} ) {
        my $cid_time = ( $cid->[1] / 1000.0 ) - $wnd_start;

        push @associations, $cid_time if ( $cid_time >= 0 );
    }
    @associations = sort { $a <=> $b } @associations;
    push @res, \@associations;

    return wantarray ? @res : \@res;
}

sub dataset {
    my $self = shift;

    return $self->{route}->dataset;
}

# returns ref to array of connection identifiers
# \[CID, timestamp start milliseconds, timestamp end milliseconds, src ae title, src host name, dst ae title, dst hostname, dst port, data size, data receive time ms]
sub cids {
    my $self = shift;

    return $self->{cached_cids} if exists $self->{cached_cids};

    my $cids = $self->{route}->getStr('cids');

    my %my_cids;

    if ( defined($cids) && !$cids->isLeaf ) {
        my $uids     = $self->uids;
        my $num_uids = scalar( @{$uids} );

        my $my_ae   = $self->my_ae;
        my $my_host = $self->my_host;

        for ( my $i = 0 ; $i < $cids->cardStr() ; $i++ ) {
            my $s = $cids->getStr($i);

            if ( defined($s) && !$s->isLeaf ) {

                my ( $cid_begin_time, $cid_end_time, $data_sent_size, $data_send_spent_time ) =
                  ( $s->getStrValueDef( 0, 't1' ), $s->getStrValueDef( 0, 't2' ), 0, 0 );

                my $cid = $s->getName();

                $my_cids{$cid} = [
                    ( $cid || 0 ) + 0,                $cid_begin_time,
                    $cid_end_time,                    $my_ae,
                    $my_host,                         $s->getStrValueDef( '', 'ae' ),
                    $s->getStrValueDef( '', 'host' ), $s->getStrValueDef( '', 'port' ),
                    $data_sent_size,                  $data_send_spent_time
                ];
            }
        }

        for ( my $j = 0 ; $j < $num_uids ; $j++ ) {
            my $uid = $uids->[$j];

            my $route_props = $self->_get_object_route_props($uid);
            if ( defined($route_props) ) {
                if ( exists( $route_props->{c} ) ) {
                    my $obj_cid = $my_cids{ $route_props->{c} };

                    if ( defined($obj_cid) ) {
                        my ( $t1, $t2, $s1, $st ) =
                          ( $route_props->{t1} || 0, $route_props->{t2} || 0, $route_props->{s1} || 0, $route_props->{s} );

                        if ( !defined($st) || $st eq 'ok' ) {
                            if ( !$obj_cid->[2] ) {
                                $obj_cid->[2] = $t2;
                            }
                            else {
                                $obj_cid->[2] = $t2 if $t2 > $obj_cid->[2];
                            }
                            $obj_cid->[8] += $s1;
                            $obj_cid->[9] += ( $t2 - $t1 + 1 );
                        }
                    }
                }
            }
        }
    }

    my @a = values %my_cids;
    $self->{cached_cids} = \@a;

    return $self->{cached_cids};
}

sub num_assocs {
    my $self = shift;

    return scalar( @{ $self->cids } );
}

1;
__END__

=head1 NAME
SOMI::Model::Route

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
