package SOMI::Model::HL7;

use strict;
use warnings;
use v5.10;

use POSIX;

use Scalar::Util qw(looks_like_number);

use Net::HL7::Message;

use File::Find;

#### Class Methods ####

sub new {

    # constructor
    my $class   = shift;
    my $storage = shift;
    my $uid     = shift;

    return undef unless defined($storage) && length( $uid || '' );

    my $self = { uid => $uid, storage => $storage };

    my $path = $storage->hl7_path($uid);

    $self->{path} = $path;

    bless $self, $class;
    return $self;
}

sub uid {
    my $self = shift;

    return $self->{uid};
}

sub storage {
    my $self = shift;

    return $self->{storage};
}

sub storage_name {
    my $self = shift;

    return $self->storage->name if defined( $self->storage() );

    return undef;
}

# get message file path
sub path {
    my $self = shift;

    return $self->{path};
}

# calculate size of hl7 message (bytes)
sub size {
    my $self = shift;

    my $size = 0;
    my $path = $self->path;

    return 0 unless -f $path;

    -s $path;
}

sub message {
    my $self = shift;

    open( my $fh, '<:raw', $self->path ) or return undef;
    my $hl7_data;

    while ( read( $fh, my $buf, 8196 ) ) {
        $hl7_data .= $buf;
    }
    close $fh;

    Net::HL7::Message->new($hl7_data);
}

sub _field {
    my $self     = shift;
    my $segment  = shift;
    my $fieldNum = shift || 1;

    my @segs = $self->message->getSegmentsByName($segment);

    return undef unless @segs;

    my $v = $segs[0]->getField($fieldNum);

    return $v unless ref($v) eq 'ARRAY';

    return join( '^', @{$v} );
}

sub patientId {
    my $self = shift;

    my $v = $self->_field( 'PID', 3 ) || $self->_field( 'PID', 4 );

    return $v ? $v : '';
}

sub patientName {
    my $self = shift;

    return $self->_field( 'PID', 5 ) || '';
}

sub patientGender {
    my $self = shift;

    return $self->_field( 'PID', 8 ) || '';
}

sub mrn {
    my $self = shift;

    return $self->_field( 'PID', 3 ) || '';
}

sub accountNumber {
    my $self = shift;

    return $self->_field( 'PID', 18 ) || '';
}

sub patientBirthDate {
    my $self = shift;

    return $self->_field( 'PID', 7 ) || '';
}

sub author {
    my $self = shift;

    my ( $authorPerson, $authorRole, $authorInstitution, $authorSpecialty );

    ( $authorPerson, $authorRole ) = ( $self->_field( 'PV1', 17 ), 'Admitting Doctor' )   unless $authorPerson;
    ( $authorPerson, $authorRole ) = ( $self->_field( 'PV1', 7 ),  'Attending Doctor' )   unless $authorPerson;
    ( $authorPerson, $authorRole ) = ( $self->_field( 'PV1', 8 ),  'Referring Doctor' )   unless $authorPerson;
    ( $authorPerson, $authorRole ) = ( $self->_field( 'PV1', 9 ),  'Consulting Doctor' )  unless $authorPerson;
    ( $authorPerson, $authorRole ) = ( $self->_field( 'ORC', 12 ), 'Ordering Provider' )  unless $authorPerson;
    ( $authorPerson, $authorRole ) = ( $self->_field( 'ORC', 10 ), 'Authoring Provider' ) unless $authorPerson;

    $authorInstitution = $self->_field( 'ORC', 17 ) || $self->_field( 'MSH', 4 );

    return ( $authorPerson || '', $authorRole || '', $authorInstitution || '', $authorSpecialty || '' );
}

sub universalServiceID {
    my $self = shift;

    return $self->_field( 'OBR', 4 ) || '';
}

sub observationDateTime {
    my $self = shift;

    return $self->_field( 'OBR', 7 ) || '';
}

1;
__END__

=head1 NAME
SOMI::Model::HL7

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
