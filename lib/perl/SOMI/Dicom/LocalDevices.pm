package SOMI::Dicom::LocalDevices;

use strict;
use warnings;

use SOMI::Config::Table;
use SOMI::Dicom::LocalDevice;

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

# return a dicom device class SOMI::Dicom::LocalDevice by index or parameter(s) or undef if failed
sub device {
    my $self  = shift;
    my $index = shift;

    my $n;

    if ( ref($index) eq 'HASH' ) {
        if ( exists( $index->{ae} ) ) {
            $self->{table}->each(
                sub {
                    my $record = shift;

                    my $ae   = $record->get('aeLocalAETitle');
                    my $port = $record->get('aeLocalPort');

                    if ( !defined($ae) || !length($ae) ) {
                        my $address = SOMI::Dicom::Address->new( $record->get('address') );
                        $ae   = $address->ae;
                        $port = $address->port;
                    }

                    if ( exists( $index->{port} ) ) {
                        if ( ( $ae eq $index->{ae} ) && ( $port == $index->{port} ) ) {
                            $n = $record;
                            return 0;
                        }
                    }
                    else {
                        if ( $ae eq $index->{ae} ) {
                            $n = $record;
                            return 0;
                        }
                    }
                    return 1;
                }
            );
        }
        elsif ( exists( $index->{index} ) ) {
            my $idx = $index->{index};
            $self->{table}->each(
                sub {
                    my $record = shift;
                    if ( $record->index eq $idx ) {
                        $n = $record;
                        return 0;
                    }
                    return 1;
                }
            );
        }
        elsif ( exists( $index->{storage} ) ) {
            my $storage = $index->{storage};
            $self->{table}->each(
                sub {
                    my $record = shift;
                    if ( $record->get('storage-name') eq $storage ) {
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

    return SOMI::Dicom::LocalDevice->from_record($n);
}

# return a ref to array of suitable local dicom table or undef if failed
sub devices {
    my $self  = shift;
    my $index = shift;

    my ( @n, @r );

    if ( ref($index) eq 'HASH' ) {
        if ( exists( $index->{ae} ) ) {
            $self->{table}->each(
                sub {
                    my $record = shift;

                    my $ae   = $record->get('aeLocalAETitle');
                    my $port = $record->get('aeLocalPort');

                    if ( !defined($ae) || !length($ae) ) {
                        my $address = SOMI::Dicom::Address->new( $record->get('address') );
                        $ae   = $address->ae;
                        $port = $address->port;
                    }

                    if ( exists( $index->{port} ) ) {
                        if ( ( $ae eq $index->{ae} ) && ( $port == $index->{port} ) ) {
                            my $d = SOMI::Dicom::LocalDevice->from_record($record);
                            push( @n, $d ) if defined($d);
                        }
                    }
                    else {
                        if ( $ae eq $index->{ae} ) {
                            my $d = SOMI::Dicom::LocalDevice->from_record($record);
                            push( @n, $d ) if defined($d);
                        }
                    }
                    return 1;
                }
            );
        }
        elsif ( exists( $index->{index} ) ) {
            my $idx = $index->{index};
            $self->{table}->each(
                sub {
                    my $record = shift;
                    if ( $record->index eq $idx ) {
                        push( @n, $record );
                        return 0;
                    }
                    return 1;
                }
            );
        }
        elsif ( exists( $index->{storage} ) ) {
            my $storage = $index->{storage};
            $self->{table}->each(
                sub {
                    my $record = shift;
                    if ( $record->get('storage-name') eq $storage ) {
                        push( @n, $record );
                        return 0;
                    }
                    return 1;
                }
            );
        }
    }
    else {
        my $d = $self->{table}->rec($index);
        push @n, $d if defined $d;
    }

    foreach (@n) {
        my $d = SOMI::Dicom::LocalDevice->from_record($_);
        next unless $d;
        push @r, $d;
    }
    return \@r;
}

1;
__END__

=head1 NAME
SOMI::Dicom::LocalDevices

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
