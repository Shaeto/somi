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
