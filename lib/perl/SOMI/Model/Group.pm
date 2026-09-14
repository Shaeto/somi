package SOMI::Model::Group;

use strict;
use warnings;

use SOMI::Const;
use SOMI::Utils::Config;

#### Class Methods ####

# empty object constructor
sub new {

    # constructor
    my $class = shift;

    my $self = {
        _baseDir      => SOMI::Const::GROUPS_PATH . '/',
        _groupname    => undef,
        _group        => undef,
        _groupchanged => undef
    };

    bless $self, ref($class) || $class;

    return $self;
}

sub read {
    my $class = shift;
    my $name  = shift;

    return undef unless defined $name && length($name);

    $class->{_groupchanged} = undef;
    $class->{_groupname}    = $name;
    $class->{_group}        = SOMI::Utils::Config->load( $class->{_baseDir} . "$name" . ".grp" );

    return $class;
}

sub get_group_list {
    return { Administrators => 1 };
}

sub get_type {
    'local';
}

sub get_name {
    'Administrators';
}

sub get_property {
    'not implemented';
}

sub get_groupRights {
    my $class = shift;

    return undef unless $class->{_group};

    return $class->{_group}->config();
}

sub update {
    1;
}

1;
__END__

=head1 NAME
SOMI::Model::Group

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
