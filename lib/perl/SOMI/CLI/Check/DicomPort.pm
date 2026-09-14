package SOMI::CLI::Check::DicomPort;

# find secure and not-secure dicom devices located on the same port

use parent 'SOMI::CLI::Check';

use strict;
use warnings;

use SOMI::Lib;

use SOMI::Dicom::LocalDevices;

sub priority {
    return 7;
}

sub group {
    return 'router';
}

sub description {
    return 'dicom ports check';
}

sub run {
    my $self = shift;

    my $x = SOMI::Dicom::LocalDevices->new();

    if ( !ref($x) ) {
        $self->warn( 'get local devices', 'can not get list of local devices' );
        return $self;
    }

    my %port;

    for ( my $i = 0 ; $i < $x->num ; $i++ ) {
        my $d = $x->device($i);

        if ( !ref($d) ) {
            $self->warn( 'load device', "failed to load local dicom device $i" );
            next;
        }
        $port{ $d->port } = {} unless exists( $port{ $d->port } );
        $port{ $d->port }->{ $d->ae . ":" . $d->host . ":" . $d->port . ":" . $d->storage } =
          { ae => $d->ae, host => $d->host, storage => $d->storage, mode => $d->mode };
    }

    while ( my ( $key, $value ) = each %port ) {
        my $prev_mode;
        foreach my $dkey ( keys %{$value} ) {
            my $dmode = $value->{$dkey}->{mode};

            if ( !defined($prev_mode) ) {
                $prev_mode = $dmode;
                next;
            }
            if ( $dmode ne $prev_mode ) {
                $self->error( 'dicom ports', "mixed secure/nonsecure dicom devices on the same port $key" );
            }
        }
    }
    return $self;
}

1;

__END__

=head1 NAME
SOMI::CLI::Check::DicomPort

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
