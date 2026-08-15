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

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

    http://apache.org

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
 limitations under the License.

=cut
