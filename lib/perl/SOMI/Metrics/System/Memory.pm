package SOMI::Metrics::System::Memory;

use strict;
use warnings;

# base class for all alerts
use parent 'SOMI::Metrics::Metric';

# inherit class constructor
sub new { shift->SUPER::new(@_) }

# in parameters:
#       $man - ref to instance of SOMI::Metrics
sub run {
    my $self = shift;
    my $man  = shift;

    if ( !open( MEM, "/proc/meminfo" ) ) {
        $self->log->error("Can't open meminfo: $!");
        $self->status( 'FAILED', "error" );
        return;
    }

    my $MemTotal     = -1;
    my $MemAvailable = -1;

    while ( my $line = <MEM> ) {
        if ( index( $line, "MemTotal:" ) == 0 ) {
            if ( $line =~ /^MemTotal:\s+(\d+)\s+kB\s+$/ ) {
                $MemTotal = $1 + 0;
            }
        }
        elsif ( index( $line, "MemAvailable:" ) == 0 ) {
            if ( $line =~ /^MemAvailable:\s+(\d+)\s+kB\s+$/ ) {
                $MemAvailable = $1 + 0;
            }
        }
    }
    close MEM;

    if ( $MemTotal < 0 || $MemAvailable < 0 ) {
        $self->log->error("meminfo reported wrong MemTotal/MemAvailable sizes!");
        $self->status( 'FAILED', "error" );
        return;
    }

    my $r_maxsize = 100 - int( 100 * $MemAvailable / $MemTotal );

    $self->metric($r_maxsize);

    return;
}

1;
__END__

=head1 NAME
SOMI::Metrics::System::Memory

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
