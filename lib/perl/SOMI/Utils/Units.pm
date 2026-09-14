package SOMI::Utils::Units;

use strict;
use warnings;

use v5.10;

use SOMI::Locale;
use Math::BigInt;

# formats number of bytes to the nearest size category
sub formatSize {
    my $value = shift;

    return '0 b' unless defined($value) && length($value);

    $value = sprintf( "%.2f", $value / 1024 );
    if ( $value > 1024 ) {
        $value = sprintf( "%.2f", $value / 1024 );
    }
    else { $value .= " kB"; return $value; }

    if ( $value > 1024 ) {
        $value = sprintf( "%.2f", $value / 1024 );
    }
    else { $value .= " MB"; return $value; }

    if ( $value > 1024 ) {
        $value = sprintf( "%.2f", $value / 1024 );
    }
    else { $value .= " GB"; return $value; }

    $value .= " TB";

    return $value;
}

# parses size with category to number of bytes
sub parseSize {
    my $value = shift;

    if ($value =~ /^\s*(\d+)\s*([bBkKmMgGtT])/) {
        my $n = Math::BigInt->new($1);
        my $cat = uc($2);
        if ($cat eq 'B') {
            $value = $n->bstr;
        } elsif ($cat eq 'K') {
            $value = $n->bmul(1024)->bstr;
        } elsif ($cat eq 'M') {
            $value = $n->bmul(1024*1024)->bstr;
        } elsif ($cat eq 'G') {
            $value = $n->bmul(1024*1024*1024)->bstr;
        } elsif ($cat eq 'T') {
            $value = $n->bmul(1024*1024*1024)->bmul(1024)->bstr;
        }
    }

    return $value;
}

# formats time in seconds to format: day hour min sec
sub formatTime {
    my $t = shift;
    my $opts = shift;

    return '0' unless defined($t) && length($t);

    my $days = 0;
    if ( $t >= 86400 ) { $days = int( $t / 86400 ); $t = $t - $days * 86400; }

    my $hour = 0;
    if ( $t >= 3600 ) { $hour = int( $t / 3600 ); $t = $t - $hour * 3600; }

    my $min = 0;
    if ( $t >= 60 ) { $min = int( $t / 60 ); $t = $t - $min * 60; }

    my $res = '';
    if ( $days > 0 ) {
        $res = formatDay($days);
    }
    if ( $hour > 0 ) {
        $res .= ' ' if length $res;
        $res .= formatHour($hour);
    }
    if ( $min > 0 ) {
        $res .= ' ' if length $res;
        $res .= formatMinute($min);
    }
    if ( $t >= 1 ) {
        $res .= ' ' if length $res;
        $res .= formatSecond($t);
    }

    if (defined($opts) && ref($opts) eq 'HASH') {
      $res = SOMI::Locale::gettext('in ') . $res if $opts->{ 'add_in' };
    }

    return $res;
}

# formats time in milliseconds to format: day hour min sec msec
sub formatTimeMS {
    my $t = shift;

    my $v = $t % 1000;
    my $s = "$v msec";
    $t = int( $t / 1000 );
    return $s unless $t;

    $v = $t % 60;
    $s = "$v sec $s";
    $t = int( $t / 60 );
    return $s unless $t;

    $v = $t % 60;
    $s = formatMinute($v) . ' ' . $s;
    $t = int( $t / 60 );
    return $s unless $t;

    $v = $t % 60;
    $s = formatHour($v) . ' ' . $s;
    $t = int( $t / 60 );
    return $s unless $t;

    $v = $t % 24;
    $s = formatDay($v) . ' ' . $s;
    $t = int( $t / 24 );

    return $s;
}

# formats time in seconds
sub formatSecond {
    my $v = shift // 0;

    return sprintf(SOMI::Locale::ngettext('%d sec', '%d sec', $v), $v);
}

# formats time in mins
sub formatMinute {
    my $v = shift // 0;

    return sprintf(SOMI::Locale::ngettext('%d min', '%d mins', $v), $v);
}

# formats time in hours
sub formatHour {
    my $v = shift // 0;

    return sprintf(SOMI::Locale::ngettext('%d hour', '%d hours', $v), $v);
}

# formats time in days
sub formatDay {
    my $v = shift // 0;

    return sprintf(SOMI::Locale::ngettext('%d day', '%d days', $v), $v);
}

# formats time in weeks
sub formatWeek {
    my $v = shift // 0;

    return sprintf(SOMI::Locale::ngettext('%d week', '%d weeks', $v), $v);
}

# formats time in months
sub formatMonth {
    my $v = shift // 0;

    return sprintf(SOMI::Locale::ngettext('%d month', '%d months', $v), $v);
}

# formats time in years
sub formatYear {
    my $v = shift // 0;

    return sprintf(SOMI::Locale::ngettext('%d year', '%d years', $v), $v);
}

use constant FORMAT_SIZE_UNITS => qw(B KB MB GB);

# formats speed from input value in b/s
sub formatSpeed {
    my $value = shift;

    my $num_formats = scalar(FORMAT_SIZE_UNITS) - 1;
    my $i           = 0;
    while (1) {
        if ( $value < 1024 || $i == $num_formats ) {
            $value = sprintf( "%.2f %s/s", $value, (FORMAT_SIZE_UNITS)[$i] );
            last;
        }
        $i++;
        $value /= 1024.0;
    }

    return $value;
}

1;
__END__

=head1 NAME
SOMI::Utils::Units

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
