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
