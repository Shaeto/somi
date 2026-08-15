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
