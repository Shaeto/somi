package SOMI::Utils::DateTime;

use strict;
use warnings;

use Time::Local;
use POSIX qw(mktime strftime);

sub router_datetime {
    return POSIX::strftime( '%x %X %Z', localtime(time) );
}

sub format_datetime {
    my $t      = shift;
    my $format = shift || '%Y-%m-%d %T';

    return '--/--/--' unless $t;

    return POSIX::strftime( $format, localtime($t) );
}

sub tounix {
    my $str = shift;

    my $dt;

    if ( $str =~ /(\d{4})[\-\.](\d{1,2})[\-\.](\d{1,2})/g ) {
        $dt = POSIX::mktime( 0, 0, 0, $3, $2, $1 );
    }
    elsif ( $str =~ /(\d{1,2})[\-\.](\d{1,2})[\-\.](\d{4})/g ) {
        $dt = POSIX::mktime( 0, 0, 0, $1, $2, $3 );
    }
    elsif ( $str =~ /(\d{1,2})\/(\d{1,2})\/(\d{4})/g ) {
        $dt = POSIX::mktime( 0, 0, 0, $1, $2, $3 );
    }

    return 0 unless $dt;

    return $dt;
}

# internal function
sub _parse_time_iso8601_ms {
    my $timestamp = shift;

    if (   $timestamp =~ /^(\d{4})-(\d{2})-(\d{2})(?:T| )(\d{2}):(\d{2}):(\d{2})(|\.\d{1,6})(|Z|[+-]{1}\d{2}:\d{2}|[+-]{1}\d{2})$/
        || $timestamp =~ /^(\d{4})(\d{2})(\d{2})T(\d{2})(\d{2})(\d{2})(|\.\d{1,6})(|Z|[+-]{1}\d{2}\d{2}|[+-]{1}\d{2})$/ )
    {
        my $time_t = timegm( $6, $5, $4, $3, $2 - 1, $1 - 1900 );
        if ( $8 ne 'Z' ) {
            my $offset = 0;

            if ( !length($8) ) {
                my @tlocal = localtime(time);
                $offset = timegm(@tlocal) - timelocal(@tlocal);
            }
            elsif ( length($8) == 3 ) {
                $offset = substr( $8, 1, 2 ) * 3600;
                $offset = -$offset if substr( $8, 0, 1 ) eq '-';
            }
            else {
                $offset = substr( $8, 1, 2 ) * 3600 + substr( $8, 4, 2 ) * 60;
                $offset = -$offset if substr( $8, 0, 1 ) eq '-';
            }
            $time_t -= $offset;
        }
        if ( length($7) ) {
            $time_t = $time_t * 1000 + substr( $7, 1, 3 );
        }
        else {
            $time_t *= 1000;
        }
        return $time_t;
    }
    elsif ( $timestamp eq 'NOW' || $timestamp eq 'TODAY' ) {
        require Time::HiRes;

        my ( $seconds, $microseconds ) = Time::HiRes::gettimeofday();
        return $seconds * 1000 + int( $microseconds / 1000 );
    }

    return undef;
}

# internal function
sub _parse_period_iso8601 {
    my $timestamp = shift;

    my @P = ( 'Y', 0, 'M', 0, 'W', 0, 'D', 0 );
    my @T = ( 'H', 0, 'M', 0, 'S', 0 );

    my ( $period, $time );

    if ( $timestamp =~ /P([0-9YMWD\.]*)T([0-9HMS\.]+)/ ) {
        $period = $1;
        $time   = $2;
    }
    elsif ( $timestamp =~ /P([0-9YMWD\.]+)/ ) {
        $period = $1;
    }
    else {
        return undef;
    }

    if ( defined($period) && length($period) ) {
        my $pos      = 0;
        my $finished = 0;
        while ( $period =~ /([0-9]+|[0-9]+\.[0-9]+)([YMWD]{1})/g ) {
            $finished = 1 if ( pos($period) + length($1) ) >= length($period);
            my $found = 0;
            for ( ; $pos < scalar(@P) ; $pos += 2 ) {
                if ( $P[$pos] eq $2 ) {
                    $P[ $pos + 1 ] = $1 + 0;
                    $found = 1;
                    last;
                }
            }
            return undef unless $found;
        }
        return undef unless $finished;
    }

    if ( defined($time) && length($time) ) {
        my $pos      = 0;
        my $finished = 0;
        while ( $time =~ /([0-9]+|[0-9]+\.[0-9]+)([HMS]{1})/g ) {
            $finished = 1 if ( pos($time) + length($1) ) >= length($time);
            my $found = 0;
            for ( ; $pos < scalar(@T) ; $pos += 2 ) {
                if ( $T[$pos] eq $2 ) {
                    $T[ $pos + 1 ] = $1 + 0;
                    $found = 1;
                    last;
                }
            }
            return undef unless $found;
        }
        return undef unless $finished;
    }

    return [ $P[1], $P[3], $P[5], $P[7], $T[1], $T[3], $T[5] ];
}

# convert ISO 8601 formatted timestamp to UTC milliseconds unix time
sub parse_datetime_iso8601_ms {
    my $timestamp = shift;

    if ( $timestamp =~ /^(P[0-9YMWDTHMS\.]+)\/([0-9TZ\+\-\:\. ]+|TODAY|NOW)$/ ) {

        # Period/Time
        my $p = _parse_period_iso8601($1);
        my $t = _parse_time_iso8601_ms($2);

        return undef unless defined($t) && defined($p);

        # считаем по упрощенной формуле иначе очуметь можно с этими календарями
        my $d = $p->[0] * 365;
        $d += int( $p->[1] * 30.4167 );
        $d += int( $p->[2] * 7 );
        $d += $p->[3];
        $d *= 24 * 60 * 60;
        $d += $p->[4] * 60 * 60;
        $d += $p->[5] * 60;
        $d += $p->[6];
        $d *= 1000;
        return undef unless $t > $d;
        return $t - $d;
    }
    elsif ( $timestamp =~ /^([0-9TZ\+\-\:\. ]+|TODAY|NOW)\/(P[0-9YMWDTHMS\.]+)$/ ) {

        # Time/Period
        my $t = _parse_time_iso8601_ms($1);
        my $p = _parse_period_iso8601($2);

        return undef unless defined($t) && defined($p);

        # считаем по упрощенной формуле иначе очуметь можно с этими календарями
        my $d = $p->[0] * 365;
        $d += int( $p->[1] * 30.4167 );
        $d += int( $p->[2] * 7 );
        $d += $p->[3];
        $d *= 24 * 60 * 60;
        $d += $p->[4] * 60 * 60;
        $d += $p->[5] * 60;
        $d += $p->[6];
        $d *= 1000;
        return $t + $d;
    }

    # pure time ?
    return _parse_time_iso8601_ms($timestamp);
}

# convert UTC milliseconds unix timestamp to ISO 8601 formatted date/time string
# by default converts to local time zone or you can provide second parameter containing time zone shift in minutes
sub format_datetime_iso8601_ms {
    my $unix_utc_time_ms = shift;
    my $tz_shift_min     = shift;

    my $seconds = int( $unix_utc_time_ms / 1000 );
    my $ms      = int( $unix_utc_time_ms - $seconds * 1000 );
    my @tm;
    if ( !defined($tz_shift_min) ) {
        @tm = localtime($seconds);
        my $gmt_offset_in_seconds = timegm(@tm) - timelocal(@tm);

        $tz_shift_min = int( $gmt_offset_in_seconds / 60 );

    }
    else {
        @tm = ( gmtime($seconds), -1 );
    }

    my $tz_str;

    if ( $tz_shift_min == 0 ) {
        $tz_str = 'Z';
    }
    else {
        my $hours = int( abs($tz_shift_min) / 60 );
        my $mins  = int( abs($tz_shift_min) % 60 );

        $tz_str = sprintf( '%s%02d:%02d', ( $tz_shift_min < 0 ? '-' : '+' ), $hours, $mins );
    }

    if ($ms) {
        return
          sprintf( "%04d-%02d-%02dT%02d:%02d:%02d.%03d%s", $tm[5] + 1900, $tm[4] + 1, $tm[3], $tm[2], $tm[1], $tm[0], $ms,
            $tz_str );
    }

    return sprintf( "%04d-%02d-%02dT%02d:%02d:%02d%s", $tm[5] + 1900, $tm[4] + 1, $tm[3], $tm[2], $tm[1], $tm[0], $tz_str );
}

# same as above but for seconds
# convert UTC Seconds unix timestamp to ISO 8601 formatted date/time string
sub format_datetime_iso8601 {
    my $p1 = shift;
    my $p2 = shift;

    return format_datetime_iso8601_ms( $p1 * 1000, $p2 );
}

sub timezone {
    my $self = shift;

    my @t                     = localtime(time);
    my $gmt_offset_in_seconds = timegm(@t) - timelocal(@t);

    if ( $gmt_offset_in_seconds == 0 ) {
        return 'Z';
    }

    my $hours = int( abs($gmt_offset_in_seconds) / 3600 );
    my $mins  = int( abs($gmt_offset_in_seconds) % 60 );

    return sprintf( '%s%02d:%02d', ( $gmt_offset_in_seconds < 0 ? '-' : '+' ), $hours, $mins );
}

1;
__END__

=head1 NAME
SOMI::Utils::DateTime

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
