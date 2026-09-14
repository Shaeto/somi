package SOMI::Model::Graph;

use strict;
use warnings;

use POSIX;

# binary search
# returns position of segment containing provided start time
# or -1 - if value < lowest segment
# -2 - if value > higest segment
sub fast_find {
    my $segs       = $_[0];
    my $start_time = $_[1];

    my ( $top, $bottom, $middle, $n ) = ( scalar( @{$segs} ) / 3, 0, 0 );

    return -1 if ( $top == 0 );

    while (1) {
        $middle = int( ( $top + $bottom ) / 2 );
        $n      = $segs->[ $middle * 3 ];
        return $middle if ( $start_time >= $n && $start_time <= $segs->[ $middle * 3 + 1 ] );
        last           if ( ( $bottom + 1 ) >= $top );
        if ( $n < $start_time ) {
            $bottom = $middle;
        }
        else {
            $top = $middle;
        }
    }
    return $n < $start_time ? -2 : -1;
}

sub splice_segs {

    # ref to array of triples (start time, end time, speed in bytes/sec)
    my $segs       = $_[0];
    my $start_time = $_[1];
    my $end_time   = $_[2];
    my $speed      = $_[3];

    return if ( $start_time == $end_time || $speed == 0 );

    # find first matching segment
    my $s1 = fast_find( $segs, $start_time );

    my $num_segs = scalar( @{$segs} ) / 3;

    # cut frame if out of segments
    if ( $s1 == -1 ) {
        return if $segs->[0] >= $end_time;
        $s1         = 0;
        $start_time = $segs->[0];
    }
    elsif ( $s1 == -2 ) {
        $s1 = $num_segs - 1;
        return if $segs->[ $num_segs * 3 + 1 ] >= $start_time;
        $end_time = $segs->[ $num_segs * 3 + 1 ];
    }
    my $frame_len = $end_time - $start_time;

    # find last matching segment
    my $s2 = $s1;
    while ( $segs->[ $s2 * 3 + 1 ] < $end_time && $s2 < $num_segs ) {
        $s2++;
    }
    my @slices;

    my $si = $s1;
    while ( $si <= $s2 ) {
        if ( $si > $s1 && $si < $s2 ) {
            push @slices, $segs->[ $si * 3 ], $segs->[ $si * 3 + 1 ], $segs->[ $si * 3 + 2 ] + $speed;
        }
        else {
            if ( $si == $s1 ) {
                if ( $segs->[ $si * 3 ] < $start_time ) {
                    push @slices, $segs->[ $si * 3 ], $start_time, $segs->[ $si * 3 + 2 ];
                }
                if ( $s2 > $s1 ) {
                    push @slices, $start_time, $segs->[ $si * 3 + 1 ], $segs->[ $si * 3 + 2 ] + $speed;
                }
                else {
                    push @slices, $start_time, $end_time, $segs->[ $si * 3 + 2 ] + $speed;
                }
            }

            if ( $si == $s2 ) {
                if ( $s2 > $s1 ) {
                    push @slices, $segs->[ $si * 3 ], $end_time, $segs->[ $si * 3 + 2 ] + $speed;
                }
                if ( $segs->[ $si * 3 + 1 ] > $end_time ) {
                    push @slices, $end_time, $segs->[ $si * 3 + 1 ], $segs->[ $si * 3 + 2 ];
                }
            }
        }
        $si++;
    }
    splice( @{$segs}, $s1 * 3, 3 * ( $s2 - $s1 + 1 ), @slices );
}

sub make_graph_line {
    my $chunks = shift;

    # graph window start time in unix seconds
    my $window_start = shift;

    # graph window length in seconds
    my $window_len = shift;

    my @graph = ();

    my $num_chunks = scalar @{$chunks};

    return \@graph unless $num_chunks;

    my $min_time = floor( $chunks->[0]->[0] / 1000.0 );
    my $max_time = ceil( $chunks->[ $num_chunks - 1 ]->[1] / 1000.0 );

    $window_start = $min_time unless defined $window_start;
    $window_len   = ( $max_time - $window_start + 1 )
      unless $window_len;

    my @segs = ( 0, $window_len, 0 );

    for ( my $i = 0 ; $i < $num_chunks ; $i += 1 ) {
        my $a = ( $chunks->[$i]->[0] / 1000 );
        my $b = ( $chunks->[$i]->[1] / 1000 );
        next if $a == $b;

        my $s = $chunks->[$i]->[2] / ( $b - $a );

        $s = int($s);

        splice_segs( \@segs, int( ( $a - $window_start ) * 1000 ) / 1000.0, int( ( $b - $window_start ) * 1000 ) / 1000.0, $s );
    }

    if (0) {

        # todo: remove spikes
        my $num_points = scalar(@graph) / 6;
        for ( my $i = 0 ; $i < $num_points ; $i++ ) {
            my $len = $segs[ $i * 6 + 3 ] - $segs[ $i * 6 ];
        }
    }

    my $num = scalar(@segs);
    my ( $prev, $pa, $ps ) = ( 0, 0, 0 );
    for ( my $i = 0 ; $i < $num ; $i += 3 ) {
        my ( $a, $s ) = ( $segs[$i], 1024 * int( $segs[ $i + 2 ] / 1024 ) );
        if ( !$prev ) {
            $prev = 1;
            $pa   = $a;
            $ps   = $s;
        }
        else {
            if ( $s == $ps ) {
                $pa = $a;
                next;
            }
            push @graph, [ $pa, $ps ];
            $pa = $a;
            $ps = $s;
        }
    }
    if ($num) {
        push @graph, [ $segs[ ( $num / 3 - 1 ) * 3 ], 1024 * int( $segs[ ( $num / 3 - 1 ) * 3 + 2 ] / 1024 ) ];
        push @graph, [ $segs[ ( $num / 3 - 1 ) * 3 + 1 ], 1024 * int( $segs[ ( $num / 3 - 1 ) * 3 + 2 ] / 1024 ) ];
    }

    return \@graph;
}

1;
__END__

=head1 NAME
SOMI::Model::Graph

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
