package SOMI::Model::Send;

use strict;
use warnings;

use SOMI::Dsi::Dataset;
use SOMI::Utils::Parser;
use SOMI::Model::Graph;

#### Class Methods ####

sub new {

    # constructor
    my $class = shift;

    # reference to SOMI::Model::Study
    my $study = shift;
    my $send  = shift;

    return undef
      unless $send && !$send->isLeaf();

    my $self = {
        study            => $study,
        send             => $send,
        cache            => {},
        cached_obj_props => {}
    };

    bless $self, $class;
    return $self;
}

sub subject {
    my $self = shift;

    return $self->{send}->getStrValueDef( 'study', 'subject' );
}

sub added {
    my $self = shift;

    return $self->{send}->getStrValueDef( 0, 'started' );
}

sub commit_required {
    my $self = shift;

    return $self->{send}->getStrValueDef( 0, 'commitreq' );
}

# temp solution, need to get real start time
sub started {
    my $self = shift;

    my ( $started, $finished ) = $self->send_time;

    return $started;
}

sub finished {
    my $self = shift;

    my ( $started, $finished ) = $self->send_time;

    return $finished;
}

# get send priority
sub priority {
    my $self = shift;

    return $self->{send}->getStrValueDef( 0, 'priority' );
}

# get send path UID
sub uid {
    my $self = shift;

    return $self->{send}->getName;
}

# connection id
sub cid {
    my $self = shift;

    return $self->{send}->getStrValueDef( '', 'cid' );
}

# calling ae title
sub my_ae {
    my $self = shift;

    return $self->{send}->getStrValueDef( '', 'my_ae' );
}

# calling host name (interface address)
sub my_host {
    my $self = shift;

    return $self->{send}->getStrValueDef( '', 'my_host' );
}

# return array of sent objects UIDs
sub uids {
    my $self = shift;

    return $self->{uids} if exists $self->{uids};

    my @uids = ();

    my $study = $self->{study};

    if ($study) {
        for ( my $si = 0 ; $si < $study->num ; $si++ ) {
            my $series = $study->series($si);
            if ($series) {
                for ( my $oi = 0 ; $oi < $series->num ; $oi++ ) {
                    my $obj = $series->object($oi);
                    if ($obj) {

                        # for manual send ALL objects are matched
                        push( @uids, $obj->uid );
                    }
                }
            }
        }
    }
    else {
        for ( my $idx = 0 ; $idx < $self->{send}->cardStr() ; $idx++ ) {
            my $str = $self->{send}->getStr($idx);

            if ( defined($str) && $str->isLeaf ) {
                my $v = $str->getValue();
                push @uids, $str->getName() if ( defined($str) && index( $v, 't1=' ) );
            }
        }
    }

    $self->{uids} = \@uids;

    return \@uids;
}

# return number of sent objects UIDs
sub num {
    my $self = shift;

    return scalar( @{ $self->uids } );
}

sub num_sent {
    my $self = shift;

    my $n = $self->num;
    my $r = 0;

    for ( my $i = 0 ; $i < $n ; $i++ ) {
        $r++ if $self->object_is_sent($i);
    }

    return $r;
}

# return path send status
sub send_status {
    my $self = shift;

    return $self->{cached_send_status} if exists $self->{cached_send_status};

    my $status      = 0;
    my $num_sent    = 0;
    my $num_failed  = 0;
    my $num_notsent = 0;
    my $uids        = $self->uids;

    my $n = $self->num;
    for ( my $i = 0 ; $i < $n ; $i++ ) {
        my $obj_status = $self->uid_send_status( $uids->[$i] );

        if ( !defined($obj_status) ) {
            $num_notsent++;
        }
        elsif ( $obj_status ne 'ok' ) {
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

    $self->{cached_send_status} = $status;

    return $status;
}

sub _get_object_send_props {
    my $self = shift;
    my $uid  = shift;

    return undef unless defined($uid) && length($uid);

    return $self->{cached_obj_props}->{$uid} if exists( $self->{cached_obj_props}->{$uid} );

    my $obj_props = $self->{send}->getStr($uid);

    return undef unless defined($obj_props);

    my $obj_send_props = alist_to_hash( $obj_props->getValue );
    $self->{cached_obj_props}->{$uid} = $obj_send_props;

    return $obj_send_props;
}

# return object UID by index
sub object_uid {
    my $self = shift;
    my $idx  = shift;

    my $uids = $self->uids;

    return undef if $idx < 0 || $idx >= scalar( @{$uids} );

    return $uids->[$idx];
}

# return object send (unix) time by UID, 0 if was not sent or undef if UID is not valid
sub uid_is_sent {
    my $self = shift;
    my $uid  = shift;

    return undef unless defined($uid) && length($uid);

    my $obj_send_props = $self->_get_object_send_props($uid);

    return -1 unless defined($obj_send_props);

    my $t2 = $obj_send_props->{'t2'} || 0;

    return int( $t2 / 1000 );
}

sub reason {
    my $self = shift;

    return $self->{cached_reason} if exists( $self->{cached_reason} );

    my $reason = $self->{send}->getStrValueDef( '', 'reason' );
    $self->{cached_reason} = $reason;

    return $reason;
}

# return object send status (ok or error message) by UID or undef if UID is not valid
# (cid, send begin time, send end time, send size, status)
sub uid_send_status {
    my $self = shift;
    my $uid  = shift;

    return undef unless defined($uid) && length($uid);

    my $obj_send_props = $self->_get_object_send_props($uid);

    if ( !defined($obj_send_props) ) {
        return ( 0, 0, 0, 0, 'didnt try' );
    }

    my $status;
    my ( $cid, $t1, $t2, $s1 ) = ( 0, 0, 0, 0 );

    if ( exists $obj_send_props->{'t2'} ) {
        $t1  = $obj_send_props->{'t1'} || 0;
        $t2  = $obj_send_props->{'t2'} || 0;
        $s1  = ( $obj_send_props->{'s1'} || 0 ) + 0;
        $cid = ( $obj_send_props->{'c'}  || 0 ) + 0;
    }
    elsif ( exists $obj_send_props->{''} ) {
        $t2 = ( $obj_send_props->{''} || 0 ) * 1000;
        $t1 = $t2;
    }
    else {
        return ( 0, 0, 0, 0, 'didnt try' );
    }

    if ( exists $obj_send_props->{'s'} ) {
        $status = $obj_send_props->{'s'};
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

# return object send (unix) time by index, 0 if was not sent
sub object_is_sent {
    my $self = shift;
    my $idx  = shift;

    my $uid = $self->object_uid($idx);

    return $self->uid_is_sent($uid);
}

# return object send status (ok or error message) by index
sub object_send_status {
    my $self = shift;
    my $idx  = shift;

    my $uid = $self->object_uid($idx);

    return $self->uid_send_status($uid);
}

# return unix time if object is commited or 0 if not
# by object uid
sub uid_is_commited {
    my $self = shift;
    my $uid  = shift;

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

    return ( undef, undef ) unless defined($uid) && length($uid);

    my $obj_send_props = $self->_get_object_send_props($uid);

    return ( undef, undef ) unless defined($obj_send_props);

    return ( undef, undef ) unless exists $obj_send_props->{'ct'};

    my $status;
    my $time;

    $time = $obj_send_props->{'ct'};

    if ( exists $obj_send_props->{'cs'} ) {
        $status = $obj_send_props->{'cs'};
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

    return $self->{send}->getStrValueDef( 0, 'commit_status' );
}

# return time of the first commit request or 0
sub commited {
    my $self = shift;

    my $commits = $self->{send}->getStr('commits');
    return 0 unless $commits && !$commits->isLeaf && $commits->cardStr;

    my $transaction_params = alist_to_hash( $commits->getStr(0)->getValue );

    return ( $transaction_params->{t1} + 0 );
}

# calculate relative and absolute transfer speeds
sub calc_cache_speed {
    my $self = shift;

    my $uids = $self->uids;

    # first make a sorted list of sending results
    my @sending_results = ();
    my $n               = $self->num;
    for ( my $i = 0 ; $i < $n ; $i++ ) {
        my $params = $self->_get_object_send_props( $uids->[$i] );

        next unless defined($params);

        if ( exists( $params->{'t2'} ) ) {
            my @a = ( $params->{'t1'} || 0, $params->{'t2'} || 0, $params->{'s1'} || 0 );
            push @sending_results, [@a];
        }
        else {

            # old style sending results
            my $obj = $self->{study}->object( $uids->[$i] );
            if ( $obj && exists( $params->{''} ) ) {
                my @a = ( 0, $params->{''} * 1000, $obj->dicom_size );
                push @sending_results, [@a];
            }
        }
    }

    my @sorted_sending_results = sort { $a->[1] cmp $b->[1] } @sending_results;

    # okay now check resulting array, fix object sending start time if necessary
    for ( my $i = 0 ; $i < scalar @sorted_sending_results ; $i++ ) {
        if ( $sorted_sending_results[$i]->[0] == 0 ) {
            if ( $i == 0 ) {
                $sorted_sending_results[$i]->[0] = $self->added * 1000;
            }
            else {
                $sorted_sending_results[$i]->[0] =
                  $sorted_sending_results[ $i - 1 ]->[1];
            }
        }

        if ( $sorted_sending_results[$i]->[0] >= $sorted_sending_results[$i]->[1] ) {
            $sorted_sending_results[$i]->[1] =
              $sorted_sending_results[$i]->[0] + 500;
        }
    }

    $self->{cached_sending_results} = \@sorted_sending_results;

    # total objects sending time in ms
    my $total_time = 0;

    # total objects size in bytes
    my $total_size = 0;

    for my $r (@sorted_sending_results) {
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
    $n = scalar @sorted_sending_results;

    $total_time = 0;
    if ( $n >= 1 ) {
        $total_time = $sorted_sending_results[ $n - 1 ]->[1] - $sorted_sending_results[0]->[0];
    }

    if ( $total_time != 0 ) {
        $rel_speed = int( $total_size * 1000 / $total_time );
    }
    $self->{cached_rel_speed} = $rel_speed;

    return $self;
}

# bytes/sec absolutely (dicom network) transfer speed
sub abs_speed {
    my $self = shift;

    return $self->{cached_abs_speed} if exists $self->{cached_abs_speed};

    return $self->calc_cache_speed->{cached_abs_speed};
}

# bytes/sec relative (dicom network + image waiting and delays) transfer speed
sub rel_speed {
    my $self = shift;

    return $self->{cached_rel_speed} if exists $self->{cached_rel_speed};

    return $self->calc_cache_speed->{cached_rel_speed};
}

# returns pair (start send time, end send time) in seconds or milliseconds (if return_ms is defined)
sub send_time {
    my $self      = shift;
    my $return_ms = shift;

    $self->calc_cache_speed unless exists $self->{cached_sending_results};

    my $send_stat = $self->{cached_sending_results};

    my $n = scalar @{$send_stat};

    my $start_time = 0;
    my $end_time   = 0;

    if ( $n >= 1 ) {
        $start_time = $return_ms ? $send_stat->[0]->[0]        : int( $send_stat->[0]->[0] / 1000 );
        $end_time   = $return_ms ? $send_stat->[ $n - 1 ]->[1] : int( $send_stat->[ $n - 1 ]->[1] / 1000 );
    }

    return ( $start_time, $end_time );
}

sub graph {
    my $self      = shift;
    my $wnd_start = shift;
    my $wnd_len   = shift;

    $self->calc_cache_speed unless exists $self->{cached_sending_results};

    my $send_stat = $self->{cached_sending_results};

    $wnd_start = $self->added unless $wnd_start;

    my $sgraph = SOMI::Model::Graph::make_graph_line( $send_stat, $wnd_start, $wnd_len );

    my @res = ();

    push @res, $sgraph;

    my $cids = $self->cids || [];

    my @associations;
    foreach my $cid ( sort { $a->[1] <=> $b->[1] } @{$cids} ) {
        my $cid_time = ( $cid->[1] / 1000.0 ) - $wnd_start;

        push @associations, $cid_time if ( $cid_time >= 0 );
    }
    @associations = sort { $a <=> $b } @associations;
    push @res, \@associations;

    return wantarray ? @res : \@res;
}

# ref to array containing all cids for this send
# [CID, timestamp start milliseconds, timestamp end milliseconds, src ae title, src host name, dst ae title, dst hostname, dst port, data size, data send time ms ]
sub cids {
    my $self = shift;

    return $self->{cached_cids} if exists $self->{cached_cids};

    my $cids = $self->{send}->getStr('cids');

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

            my $send_props = $self->_get_object_send_props($uid);
            if ( defined($send_props) ) {
                if ( exists( $send_props->{c} ) ) {
                    my $uid_cid = $my_cids{ $send_props->{c} };
                    my ( $t1, $t2, $s1, $st ) =
                      ( $send_props->{t1} || 0, $send_props->{t2} || 0, $send_props->{s1} || 0, $send_props->{s} );
                    if ( !defined($st) || $st eq 'ok' ) {
                        if ( !$uid_cid->[2] ) {
                            $uid_cid->[2] = $t2;
                        }
                        else {
                            $uid_cid->[2] = $t2 if $t2 > $uid_cid->[2];
                        }
                        $uid_cid->[8] += $s1;
                        $uid_cid->[9] += ( $t2 - $t1 + 1 );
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
SOMI::Model::Send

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
