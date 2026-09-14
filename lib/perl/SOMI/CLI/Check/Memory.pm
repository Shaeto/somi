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
