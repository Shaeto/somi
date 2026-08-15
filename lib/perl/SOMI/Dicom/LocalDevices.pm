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
