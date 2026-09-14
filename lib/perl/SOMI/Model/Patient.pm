package SOMI::Model::Patient;
use strict;
use warnings;
use v5.10;

use SOMI::Dsi::Dataset;

#### Class Methods ####

sub new {

    # constructor
    my $class   = shift;
    my $dataset = shift;

    return undef unless $dataset;

    my $self = { dataset => $dataset };

    bless $self, $class;
    return $self;
}

sub headerByName {
    my $self  = shift;
    my $name  = shift;
    my $value = shift;

    return undef unless defined $name && length $name;

    my $n = $self->{dataset}->get($name);
    return undef unless $n;

    return $n->getValue unless defined($value);

    # TODO: add set methods to Dsi/Dicom wrappers
    #    $n->setValue($value);

    return $self;
}

sub headerByTag {
    my $self    = shift;
    my $group   = shift;
    my $element = shift;
    my $value   = shift;

    return undef unless $group && $element;

    my $n = $self->{dataset}->get( $group, $element );
    return undef unless $n;

    return $n->getValue unless defined($value);

    # TODO: add set methods to Dsi/Dicom wrappers
    #    $n->setValue($group, $element);

    return $self;
}

# access patient id
sub id {
    my $self  = shift;
    my $value = shift;

    return $self->headerByTag( 0x0010, 0x0020 ) || '' unless defined $value;
    return $self->headerByTag( 0x0010, 0x0020, $value );
}

# access patient full name
sub name {
    my $self  = shift;
    my $value = shift;

    return $self->headerByTag( 0x0010, 0x0010 ) || '' unless defined $value;
    return $self->headerByTag( 0x0010, 0x0010, $value );
}

# access patient age
sub age {
    my $self  = shift;
    my $value = shift;

    return $self->headerByTag( 0x0010, 0x1010 ) || '' unless defined $value;
    return $self->headerByTag( 0x0010, 0x1010, $value );
}

# access patient birth date
sub dob {
    my $self  = shift;
    my $value = shift;

    return $self->headerByTag( 0x0010, 0x0030 ) || '00000000' unless defined $value;
    return $self->headerByTag( 0x0010, 0x0030, $value );
}

# access patient birth time
sub dot {
    my $self  = shift;
    my $value = shift;

    return $self->headerByTag( 0x0010, 0x0032 ) || '000000' unless defined $value;
    return $self->headerByTag( 0x0010, 0x0032, $value );
}

# access patient gender
sub sex {
    my $self  = shift;
    my $value = shift;

    return $self->headerByTag( 0x0010, 0x0040 ) || '' unless defined $value;
    return $self->headerByTag( 0x0010, 0x0040, $value );
}

1;
__END__

=head1 NAME
SOMI::Model::Patient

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
