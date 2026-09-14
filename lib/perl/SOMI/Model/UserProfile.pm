package SOMI::Model::UserProfile;

# базовый класс для доступа до данных профиля и ролей пользователя

use strict;
use warnings;

use SOMI::Roles;

#### Class Methods ####

# constructor
sub new {
    my $class  = shift;
    my $profile = shift // {};
    my $roles = shift // [];

    my $self = {
        _profile => $profile,
        _roles   => SOMI::Roles->new( $roles )
    };
    bless $self, ref($class) || $class;

    return $self;
}

sub profile {
    my $self = shift;

    return $self->{_profile};
}

sub roles {
    my $self = shift;

    return $self->{_roles};
}

#### Class properties

sub id {
    my $self = shift;

    return $self->profile->{id};
}

sub name {
    my $self = shift;

    return $self->profile->{name};
}

sub phone_number {
    my $self = shift;

    return $self->profile->{phone_number};
}

sub email {
    my $self = shift;

    return $self->profile->{email};
}

sub family_name {
    my $self = shift;

    return $self->profile->{family_name};
}

sub given_name {
    my $self = shift;

    return $self->profile->{given_name};
}

sub locale {
    my $self = shift;

    return $self->profile->{locale};
}

1;
__END__

=head1 NAME
SOMI::Model::UserProfile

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
