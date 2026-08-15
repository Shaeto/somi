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
