package SOMI::Metrics::System::LoadAvg;

use strict;
use warnings;

use POSIX;

# base class for all alerts
use parent 'SOMI::Metrics::Metric';

# inherit class constructor
sub new { shift->SUPER::new(@_) }

# in parameters:
#	$man - ref to instance of SOMI::Metrics
sub run {
    my $self = shift;
    my $man  = shift;

    if ( !open( CPU, "/proc/cpuinfo" ) ) {
        $self->log->error("Can't open cpuinfo: $!");
        $self->status( 'FAILED', "error" );
        return;
    }
    my $num_cpu_online = scalar( map /^processor/, <CPU> );
    close CPU;

    if ( $num_cpu_online <= 0 ) {
        $self->log->error("cpuinfo reported wrong number of online cpu $num_cpu_online!");
        $self->status( 'FAILED', "error" );
        return;
    }

    if ( !open( LOADAVG, "/proc/loadavg" ) ) {
        $self->log->error("Can't open loadavg: $!");
        $self->status( 'FAILED', "error" );
        return;
    }
    my @loadavg = split( /\s+/, <LOADAVG> );
    close LOADAVG;

    if ( scalar(@loadavg) != 5 ) {
        $self->log->error( "incompatible loadavg file format (" . scalar(@loadavg) . ")!" );
        $self->status( 'FAILED', "error" );
        return;
    }

    my $last_1m_load = $loadavg[0];

    my $real_load = ( 100 * $last_1m_load ) / $num_cpu_online;

    $self->metric($real_load);

    return;
}

1;
__END__

=head1 NAME
SOMI::Metrics::System::LoadAvg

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
