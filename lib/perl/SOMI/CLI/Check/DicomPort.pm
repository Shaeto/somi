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
