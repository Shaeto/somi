package SOMI::Config::Record;

use strict;
use warnings;

# create empty record
sub new {

    # constructor
    my $class = shift;

    my $self = { _record => undef };

    bless $self, ref($class) || $class;

    return $self;
}

# load constructor
sub load {
    my $class = shift;
    my $node  = shift;

    return undef unless $node;

    my $self = { _record => $node };

    bless $self, ref($class) || $class;

    return $self;
}

sub index {
    my $self = shift;
    return $self->{_record}->{id};
}

# get a record node value
sub get {
    my $self = shift;
    my $name = shift;

    return undef unless exists $self->{_record};

    return $self->{_record}->{value}->{$name};
}

sub find {
    my $self = shift;
    my $path = shift;

    return undef unless exists $self->{_record};

    return undef;
}

# set is not implemented
sub set {
    my $self = shift;

    return $self;
}

1;
__END__

=head1 NAME
SOMI::Config::Record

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
