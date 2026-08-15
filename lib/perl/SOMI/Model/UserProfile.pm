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
