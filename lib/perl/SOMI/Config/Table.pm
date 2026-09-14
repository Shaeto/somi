package SOMI::Config::Table;

use strict;
use warnings;

#### Class Methods ####
sub new {

    # constructor
    my $class = shift;

    my $self = { _records => [] };
    bless $self, ref($class) || $class;

    return $self;
}

sub DESTROY {

    # destructor
}

sub load {
    my $class   = shift;
    my $name    = shift;
    my $records = shift // [];

    return undef unless defined $name && length $name;

    my $self = {
        _name    => $name,
        _records => $records
    };

    bless $self, ref($class) || $class;

    return $self;
}

# get number of <record> nodes
sub num {
    my $self = shift;

    return 0 unless exists $self->{_records};

    return scalar( @{ $self->{_records} } );
}

# records iterator
sub each {
    my $self = shift;
    my $proc = shift;    # subroutine

    foreach ( @{ $self->{_records} } ) {
        last unless $proc->($_);
    }
    return $self;
}

# get <record> node by position
sub rec {
    my $self = shift;
    my $pos  = shift;

    return undef unless exists $self->{_records};

    return undef if $pos < 0 || $pos >= scalar( @{ $self->{_records} } );

    # The node position in XPath is based at 1, not 0
    my $n = $self->{_records}->[$pos];

    return undef unless defined $n;

    return SOMI::Config::Record->load($n);
}

1;
__END__

=head1 NAME
SOMI::Config::Table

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
