package SOMI::Utils::DicomDate;

use strict;
use warnings;

use POSIX qw(strftime mktime);
use DateTime::Format::Strptime;

sub time_to_dateandtime {
    my $timestamp = shift;

    # not effective, rewrite it later
    my $date = POSIX::strftime( "%Y%m%d", localtime($timestamp) );
    my $time = POSIX::strftime( "%H%M%S", localtime($timestamp) );

    return ( $date, $time );
}

sub dateandtime_to_time {
    my $date = shift;
    my $time = shift;

    my $strp = DateTime::Format::Strptime->new( pattern => '%Y%m%d%H%M%S' );

    my $dt = $strp->parse_datetime("$date$time");

    return 0 unless defined($dt);

    return $dt->epoch;
}

1;
__END__

=head1 NAME
SOMI::Utils::DicomDate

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
