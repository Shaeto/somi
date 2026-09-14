package SOMI::CLI::Check::LoadAvg;

# check system average load

use parent 'SOMI::CLI::Check';

use strict;
use warnings;

use SOMI::Lib;

sub priority {
    return 1;
}

sub group {
    return 'system';
}

sub description {
    return 'Check system average load';
}

sub run {
    my $self = shift;

    if ( !open( CPU, "/proc/cpuinfo" ) ) {
        $self->error( 'cpuinfo', "Can't open cpuinfo: $!" );
        return $self;
    }
    my $num_cpu_online = scalar( map /^processor/, <CPU> );
    close CPU;

    if ( $num_cpu_online <= 0 ) {
        $self->error( 'cpuinfo', "cpuinfo reported wrong number of online cpu $num_cpu_online!" );
        return $self;
    }

    if ( !open( LOADAVG, "/proc/loadavg" ) ) {
        $self->error( 'loadavg', "Can't open loadavg: $!" );
        return $self;
    }
    my @loadavg = split( /\s+/, <LOADAVG> );
    close LOADAVG;

    if ( scalar(@loadavg) != 5 ) {
        $self->error( 'loadavg', "incompatible loadavg file format (" . scalar(@loadavg) . ")!" );
        return $self;
    }

    my $alert_load = 0.9;

    my $last_15m_load = $loadavg[2];

    my $real_load = $last_15m_load - $num_cpu_online;

    if ( $real_load > 0 ) {
        my $overload = int( ( $real_load / $num_cpu_online ) * 100.0 );

        $self->warn( 'load', "$overload% overload" );
    }
    else {
        my $idling = int( ( -$real_load / $num_cpu_online ) * 100.0 );
        $self->info( 'load', ( 100 - $idling ) . "%" );
    }
    return $self;
}

1;

__END__

=head1 NAME
SOMI::CLI::Check::LoadAvg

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
