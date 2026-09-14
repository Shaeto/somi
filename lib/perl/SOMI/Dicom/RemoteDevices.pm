package SOMI::Dicom::RemoteDevices;

use strict;
use warnings;

use SOMI::Config::Table;
use SOMI::Dicom::RemoteDevice;

#### Class Methods ####

sub new {

    # constructor
    my $class = shift;
    my $table = shift // SOMI::Config::Table->new;

    my $self = { table => $table };

    bless $self, $class;

    return $self;
}

# get number of local table
sub num {
    my $self = shift;

    return $self->{table}->num;
}

# search by index or parameter(s)
# return an instance of remote dicom device stored in SOMI::Dicom::RemoteDevice or undef if failed
sub device {
    my $self  = shift;
    my $index = shift;

    my $n;

    if ( ref($index) eq 'HASH' ) {
        my $ae   = $index->{ae};
        my $host = $index->{host};
        my $port = $index->{port};

        if ( defined($ae) ) {
            $self->{table}->each(
                sub {
                    my $record = shift;

                    my $r_ae   = $record->findvalue('aeRemoteAETitle');
                    my $r_host = $record->findvalue('aeRemoteHost');
                    my $r_port = $record->findvalue('aeRemotePort');

                    if ( !defined($r_ae) || !length($r_ae) ) {
                        my $address = SOMI::Dicom::Address->new( $record->findvalue('address') );
                        $r_ae   = $address->ae;
                        $r_host = $address->host;
                        $r_port = $address->port;
                    }

                    if ( defined($host) && defined($port) ) {
                        if ( ( $r_ae eq $ae ) && ( $r_host == $host ) && ( $r_port == $port ) ) {
                            $n = $record;
                            return 0;
                        }
                    }
                    else {
                        if ( $r_ae eq $ae ) {
                            $n = $record;
                            return 0;
                        }
                    }
                    return 1;
                }
            );
        }
        elsif ( exists( $index->{index} ) ) {
            $self->{table}->each(
                sub {
                    my $record = shift;
                    if ( $record->index eq $index->{index} ) {
                        $n = $record;
                        return 0;
                    }
                    return 1;
                }
            );
        }
    }
    else {
        $n = $self->{table}->rec($index);
    }

    return undef unless defined($n);

    return SOMI::Dicom::RemoteDevice->from_record($n);
}

# return a ref to array of suitable local dicom table or undef if failed
sub devices {
    my $self  = shift;
    my $index = shift;

    my ( @n, @r );

    if ( ref($index) eq 'HASH' ) {
        my $ae   = $index->{ae};
        my $host = $index->{host};
        my $port = $index->{port};

        if ( defined($ae) ) {
            $self->{table}->each(
                sub {
                    my $record = shift;

                    my $r_ae   = $record->get('aeRemoteAETitle');
                    my $r_host = $record->get('aeRemoteHost');
                    my $r_port = $record->get('aeRemotePort');

                    if ( !defined($r_ae) || !length($r_ae) ) {
                        my $address = SOMI::Dicom::Address->new( $record->findvalue('address') );
                        $r_ae   = $address->ae;
                        $r_host = $address->host;
                        $r_port = $address->port;
                    }

                    if ( defined($host) && defined($port) ) {
                        if ( ( $r_ae eq $ae ) && ( $r_host == $host ) && ( $r_port == $port ) ) {
                            push( @n, $record );
                        }
                    }
                    else {
                        if ( $r_ae eq $ae ) {
                            push( @n, $record );
                        }
                    }
                    return 1;
                }
            );
        }
        elsif ( exists( $index->{index} ) ) {
            $self->{table}->each(
                sub {
                    my $record = shift;
                    if ( $index->{index} eq $record->index ) {
                        push @n, $record;
                        return 0;
                    }
                    return 1;
                }
            );
        }
    }
    else {
        my $r = $self->{table}->rec($index);
        push( @n, $r ) if defined($r);
    }

    foreach (@n) {
        my $d = SOMI::Dicom::RemoteDevice->from_record($_);
        push( @r, $d ) if defined($d);
    }
    return \@r;
}

1;
__END__

=head1 NAME
SOMI::Dicom::RemoteDevices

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
