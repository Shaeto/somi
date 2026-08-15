package SOMI::CLI::Check::Memory;

# check system memory usage

use parent 'SOMI::CLI::Check';

use strict;
use warnings;

use SOMI::Lib;

sub priority {
    return 2;
}

sub group {
    return 'system';
}

sub description {
    return 'Check system memory usage';
}

sub run {
    my $self = shift;

    if ( !open( MEM, "/proc/meminfo" ) ) {
        $self->error( 'meminfo', "Can't open meminfo: $!" );
        return $self;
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
        $self->error( 'meminfo', "meminfo reported wrong MemTotal/MemAvailable sizes" );
        return $self;
    }

    my $maxsize   = 80;
    my $r_maxsize = 100 - int( 100 * $MemAvailable / $MemTotal );

    if ( $r_maxsize > $maxsize ) {
        $self->warn( 'memory', "$r_maxsize% of memory is used" );
    }
    else {
        $self->info( 'memory', "$r_maxsize% of memory is used" );
    }

    return $self;
}

1;

__END__

=head1 NAME
SOMI::CLI::Check::Memory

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
