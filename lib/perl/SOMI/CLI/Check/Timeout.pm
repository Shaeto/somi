package SOMI::CLI::Check::Timeout;

# check configs for incorrect timeouts
# todo: check local/remote hl7 devices also

use parent 'SOMI::CLI::Check';

use strict;
use warnings;

use SOMI::Lib;

use SOMI::Dicom::LocalDevices;
use SOMI::Dicom::RemoteDevices;

use constant MAXIMUM_TIMEOUT => 10000;

sub priority {
    return 10;
}

sub group {
    return 'router';
}

sub description {
    return 'check timeout settings for local/remote devices';
}

use constant MAXIMUM_TIMEOUT => 10000;

sub run {
    my $self = shift;

    my $x = SOMI::Dicom::LocalDevices->new();

    if ( !ref($x) ) {
        $self->warn( 'dicom ports', 'can not get list of local devices' );
    }
    else {
        for ( my $i = 0 ; $i < $x->num ; $i++ ) {
            my $d = $x->device($i);

            if ( !ref($d) ) {
                $self->warn( 'dicom ports', "failed to load local dicom device $i" );
                next;
            }
            if ( $d->timeout > MAXIMUM_TIMEOUT ) {
                $self->(
                    'local ae tcp timeout',
                    'local DICOM device ' . $d->ae . ":" . $d->host . ":" . $d->port . " timeout = " . $d->timeout
                );
            }
        }
    }

    $x = SOMI::Dicom::RemoteDevices->new();

    if ( !ref($x) ) {
        $self->warn( 'dicom ports', 'can not get list of remote devices' );
    }
    else {
        for ( my $i = 0 ; $i < $x->num ; $i++ ) {
            my $d = $x->device($i);

            if ( !ref($d) ) {
                $self->warn( 'dicom ports', "failed to load remote dicom device $i" );
                next;
            }
            if ( $d->timeout > MAXIMUM_TIMEOUT ) {
                $self->(
                    'remote ae tcp timeout',
                    'remote DICOM device ' . $d->ae . ":" . $d->host . ":" . $d->port . " timeout = " . $d->timeout
                );
            }
        }
    }

    return $self;
}

1;

__END__

=head1 NAME
SOMI::CLI::Check::Timeout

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
